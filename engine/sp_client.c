/* sp_client.c -- the window and the loop. Single player is a server on loopback, a field of bots and a player, all pumped
 * from here: three network programs that happen to share a process. */
#include "sp_client.h"
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include "sp_audio.h"
#include "sp_draw.h"
#include "sp_host.h"
#include "sp_input.h"

static struct {
    const SpGame *g;
    void *view;
    SDL_Window *win;
    SDL_GameController *pad;
    SpInput in;
    int playing, hosting, grabbed, quit;
    SpServer server;
    SpBots bots;
    SpLink link;
    void *demo;
    SpCmd cmd, demo_cmd;
    uint32_t last_cmd_ms, notice_ms;
    char notice[48];
} C;

static int key_of(SDL_Scancode s) {
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) return 'A' + (int)(s - SDL_SCANCODE_A);
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9) return '1' + (int)(s - SDL_SCANCODE_1);
    switch (s) {
    case SDL_SCANCODE_0: return '0';
    case SDL_SCANCODE_SPACE: return SP_KEY_SPACE;
    case SDL_SCANCODE_UP: return SP_KEY_UP;
    case SDL_SCANCODE_DOWN: return SP_KEY_DOWN;
    case SDL_SCANCODE_LEFT: return SP_KEY_LEFT;
    case SDL_SCANCODE_RIGHT: return SP_KEY_RIGHT;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: return SP_KEY_ENTER;
    case SDL_SCANCODE_ESCAPE: return SP_KEY_ESC;
    case SDL_SCANCODE_LSHIFT: return SP_KEY_LSHIFT;
    case SDL_SCANCODE_LCTRL: return SP_KEY_LCTRL;
    case SDL_SCANCODE_TAB: return SP_KEY_TAB;
    default: return 0;
    }
}
static float axis(SDL_GameControllerAxis a) {
    float v = (float)SDL_GameControllerGetAxis(C.pad, a) / 32767.0f;
    return v < -1.0f ? -1.0f : v;
}
static void read_input(void) {
    SpInput *in = &C.in;
    uint32_t was = in->pad_down;
    SDL_Event e;
    memset(in->hit, 0, sizeof in->hit);
    in->mouse_x = in->mouse_y = 0.0f;
    in->wheel = 0;
    in->mouse_hit = 0;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT) C.quit = 1;
        else if (e.type == SDL_MOUSEMOTION && C.grabbed) { in->mouse_x += (float)e.motion.xrel; in->mouse_y += (float)e.motion.yrel; }
        else if (e.type == SDL_MOUSEWHEEL) in->wheel += e.wheel.y;
        else if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP) {
            uint32_t bit = e.button.button == SDL_BUTTON_LEFT ? 1u : (e.button.button == SDL_BUTTON_RIGHT ? 2u : (e.button.button == SDL_BUTTON_MIDDLE ? 4u : 0u));
            if (e.type == SDL_MOUSEBUTTONDOWN) { in->mouse_down |= bit; in->mouse_hit |= bit; } else in->mouse_down &= ~bit;
        }
        else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            int k = key_of(e.key.keysym.scancode);
            if (e.type == SDL_KEYDOWN && !e.key.repeat && e.key.keysym.scancode == SDL_SCANCODE_F11)
                SDL_SetWindowFullscreen(C.win, (SDL_GetWindowFlags(C.win) & SDL_WINDOW_FULLSCREEN_DESKTOP) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
            if (!k) continue;
            in->down[k] = e.type == SDL_KEYDOWN;
            if (e.type == SDL_KEYDOWN && !e.key.repeat) in->hit[k] = 1;
        } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) { memset(in->down, 0, sizeof in->down); in->mouse_down = 0; }
        else if (e.type == SDL_CONTROLLERDEVICEADDED && !C.pad) C.pad = SDL_GameControllerOpen(e.cdevice.which);
        else if (e.type == SDL_CONTROLLERDEVICEREMOVED && C.pad && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(C.pad))) {
            SDL_GameControllerClose(C.pad);
            C.pad = NULL;
        }
    }
    in->pad = C.pad != NULL;
    in->lx = in->ly = in->rx = in->ry = in->lt = in->rt = 0.0f;
    in->pad_down = 0;
    if (C.pad) {
        static const struct { SDL_GameControllerButton b; uint32_t bit; } map[] = {
            { SDL_CONTROLLER_BUTTON_A, SP_PAD_A }, { SDL_CONTROLLER_BUTTON_B, SP_PAD_B }, { SDL_CONTROLLER_BUTTON_X, SP_PAD_X },
            { SDL_CONTROLLER_BUTTON_Y, SP_PAD_Y }, { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SP_PAD_LB },
            { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SP_PAD_RB }, { SDL_CONTROLLER_BUTTON_START, SP_PAD_START },
            { SDL_CONTROLLER_BUTTON_DPAD_UP, SP_PAD_UP }, { SDL_CONTROLLER_BUTTON_DPAD_DOWN, SP_PAD_DOWN },
            { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SP_PAD_LEFT }, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SP_PAD_RIGHT } };
        in->lx = axis(SDL_CONTROLLER_AXIS_LEFTX); in->ly = axis(SDL_CONTROLLER_AXIS_LEFTY);
        in->rx = axis(SDL_CONTROLLER_AXIS_RIGHTX); in->ry = axis(SDL_CONTROLLER_AXIS_RIGHTY);
        in->lt = axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT); in->rt = axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (SDL_GameControllerGetButton(C.pad, map[i].b)) in->pad_down |= map[i].bit;
    }
    in->pad_hit = in->pad_down & ~was;
}

static void notice(const char *s) { snprintf(C.notice, sizeof C.notice, "%s", s); C.notice_ms = sp_now_ms(); }

static void stop(void) {
    if (!C.playing) return;
    sp_link_close(&C.link);
    sp_bots_close(&C.bots);
    if (C.hosting) sp_server_close(&C.server);
    if (C.demo) { C.g->bot->destroy(C.demo); C.demo = NULL; }
    C.playing = C.hosting = 0;
    C.g->view->session(C.view, 0);
}
static void join(const char *host, int port, int demo) {
    C.playing = 1;
    C.g->view->session(C.view, 1);
    if (!sp_link_open(&C.link, C.g, host, port)) { notice(C.link.why); stop(); return; }
    if (demo && C.g->bot) C.demo = C.g->bot->create(demo);
}
static void play_here(const SpLaunch *l, int demo) {
    if (!sp_server_open(&C.server, C.g, &l->args, "127.0.0.1", 0)) { notice("COULD NOT START THE GAME"); return; }
    C.hosting = 1;
    int port = sp_sock_port(C.server.sock);
    join("127.0.0.1", port, demo);
    if (C.playing) sp_bots_open(&C.bots, C.g, "127.0.0.1", port, l->bots);
}
static void on_snapshot(void *u, int player, const uint8_t *buf, int len) {
    (void)u;
    C.g->view->snapshot(C.view, player, buf, len, sp_now_ms());
    if (C.demo) C.g->bot->snapshot(C.demo, player, buf, len);
}
static void step_session(uint32_t now) {
    if (C.hosting) sp_server_pump(&C.server);
    sp_bots_pump(&C.bots, now);
    sp_link_pump(&C.link, now, on_snapshot, NULL);
    if (C.link.state == SP_LINK_REFUSED || C.link.state == SP_LINK_LOST) { notice(C.link.why); stop(); return; }
    C.in.autopilot = C.demo ? &C.demo_cmd : NULL;
    memset(&C.cmd, 0, sizeof C.cmd);
    C.g->view->input(C.view, &C.in, &C.cmd);
    if (sp_since(now, C.last_cmd_ms) < (uint32_t)C.g->tick_ms) return;
    C.last_cmd_ms = now;
    if (C.demo) { memset(&C.cmd, 0, sizeof C.cmd); C.g->bot->think(C.demo, now, &C.cmd); C.demo_cmd = C.cmd; }
    sp_link_send(&C.link, &C.cmd);
}

int sp_client_run(const SpGame *g, const char *host, int port, const SpArgs *args) {
    memset(&C, 0, sizeof C);
    C.g = g;
    C.server.sock = SP_NO_SOCK;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) { fprintf(stderr, "%s: %s\n", g->name, SDL_GetError()); return 1; }
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    C.win = SDL_CreateWindow(g->name, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, flags);
    SDL_GLContext gl = C.win ? SDL_GL_CreateContext(C.win) : NULL;
    if (!gl) {                                                         /* no multisampling here: ask for less */
        if (C.win) SDL_DestroyWindow(C.win);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
        C.win = SDL_CreateWindow(g->name, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, flags);
        gl = C.win ? SDL_GL_CreateContext(C.win) : NULL;
    }
    if (!gl) { fprintf(stderr, "%s: no OpenGL window: %s\n", g->name, SDL_GetError()); SDL_Quit(); return 1; }
    int vsync = SDL_GL_SetSwapInterval(1) == 0;
    C.view = g->view->create();
    sp_audio_open(g->view, C.view);

    const char *shot = sp_arg(args, "shot", NULL);
    uint32_t t0 = sp_now_ms(), after = (uint32_t)(atof(sp_arg(args, "after", "5")) * 1000.0);
    int demo = sp_arg_int(args, "demo", 0), rc = 0;
    if (host) join(host, port, demo);
    else if (sp_arg_int(args, "play", 0)) {
        SpLaunch l;
        memset(&l, 0, sizeof l);
        l.args = *args;
        l.bots = sp_arg_int(args, "bots", 0);
        play_here(&l, demo);
    }

    while (!C.quit) {
        int w = 1280, h = 720;
        read_input();
        uint32_t now = sp_now_ms();
        SDL_GL_GetDrawableSize(C.win, &w, &h);
        if (C.playing && (C.in.hit[SP_KEY_ESC] || (C.in.pad_hit & SP_PAD_START))) {
            stop();
            C.in.hit[SP_KEY_ESC] = 0; C.in.pad_hit = 0;
            if (host) break;                                           /* `join` has no menu to go back to */
        }
        if (C.playing) step_session(now);
        if (g->mouse_look && C.grabbed != C.playing) { C.grabbed = C.playing; SDL_SetRelativeMouseMode(C.grabbed ? SDL_TRUE : SDL_FALSE); }
        SpCamera cam;
        memset(&cam, 0, sizeof cam);
        cam.aim[2] = -1.0f; cam.fov_deg = 60.0f; cam.fog_near = 1000.0f; cam.fog_far = 4000.0f;
        cam.near_plane = 1.0f; cam.far_plane = 6000.0f;
        g->view->camera(C.view, now, &cam);
        sp_draw_begin(&cam, w, h);
        g->view->world(C.view, now);
        sp_draw_hud_begin(w, h);
        if (C.playing) {
            g->view->hud(C.view, now);
            if (C.link.state == SP_LINK_CONNECTING) sp_label_c("CONNECTING...", 640, 360, 3.0f, sp_rgb(1, 1, 1));
        } else if (host) { if (sp_since(now, C.notice_ms) > 4000) { C.quit = 1; rc = 1; } }
        else {
            SpLaunch l;
            memset(&l, 0, sizeof l);
            g->view->menu(C.view, &C.in, now, &l);
            if (l.go < 0) C.quit = 1;
            else if (l.go > 0) play_here(&l, 0);
        }
        if (C.notice[0] && sp_since(now, C.notice_ms) < 4000) sp_label_c(C.notice, 640, 60, 2.6f, sp_rgb(1.0f, 0.6f, 0.4f));
        sp_draw_hud_end();
        if (shot && sp_since(now, t0) >= after) { rc = sp_screenshot(shot, w, h) ? 0 : 1; C.quit = 1; }
        SDL_GL_SwapWindow(C.win);
        if (!vsync) SDL_Delay(4);
    }
    stop();
    sp_audio_close();
    g->view->destroy(C.view);
    if (C.pad) SDL_GameControllerClose(C.pad);
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(C.win);
    SDL_Quit();
    return rc;
}
