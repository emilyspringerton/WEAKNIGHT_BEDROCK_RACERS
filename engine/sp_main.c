/* sp_main.c -- a game's command line. Build with -DSP_HEADLESS (and without sp_client, sp_draw, sp_audio) for a server box. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include "sp_host.h"
#ifndef SP_HEADLESS
#include "sp_client.h"
#endif

static volatile sig_atomic_t g_run = 1;
static void on_signal(int s) { (void)s; g_run = 0; }

static int usage(const SpGame *g, const char *exe) {
    fprintf(stderr, "%s\n"
#ifndef SP_HEADLESS
            "  %s                                     play\n"
            "  %s join HOST [--port N]                join a server\n"
#endif
            "  %s serve [--port N] [--bots N] [game options]\n"
            "  %s bots HOST [--port N] [--count N]    bots for a server somewhere else\n", g->name,
#ifndef SP_HEADLESS
            exe, exe,
#endif
            exe, exe);
    return 2;
}
static int serve(const SpGame *g, const SpArgs *a, int port) {
    static SpServer s;
    static SpBots bots;
    if (!sp_server_open(&s, g, a, sp_arg(a, "bind", NULL), port)) { fprintf(stderr, "%s: cannot open UDP port %d\n", g->name, port); return 1; }
    printf("%s: serving on UDP %d, %d players\n", g->name, sp_sock_port(s.sock), g->max_players);
    sp_bots_open(&bots, g, "127.0.0.1", sp_sock_port(s.sock), sp_arg_int(a, "bots", 0));
    while (g_run) {
        fflush(stdout);
        sp_sleep_us(sp_server_pump(&s));
        sp_bots_pump(&bots, sp_now_ms());
    }
    sp_bots_close(&bots);
    sp_server_close(&s);
    return 0;
}
static int run_bots(const SpGame *g, const char *host, int port, int count) {
    static SpBots bots;
    if (!sp_bots_open(&bots, g, host, port, count)) { fprintf(stderr, "%s: cannot start bots for %s\n", g->name, host); return 1; }
    while (g_run) { sp_bots_pump(&bots, sp_now_ms()); sp_sleep_us(4000); }
    sp_bots_close(&bots);
    return 0;
}
int sp_main(const SpGame *g, int argc, char **argv) {
    static SpArgs args;
    if (!sp_net_init()) { fprintf(stderr, "%s: no network\n", g->name); return 1; }
    const char *verb = argc > 1 && strncmp(argv[1], "--", 2) ? argv[1] : "";
    const char *host = argc > 2 && strncmp(argv[2], "--", 2) ? argv[2] : NULL;
    sp_args_parse(&args, argc - 1, argv + 1);
    int port = sp_arg_int(&args, "port", g->default_port);
    if (!strcmp(verb, "serve") || !strcmp(verb, "bots")) { signal(SIGINT, on_signal); signal(SIGTERM, on_signal); }   /* a window has SDL for that */
    if (!strcmp(verb, "serve")) return serve(g, &args, port);
    if (!strcmp(verb, "bots") && host) return run_bots(g, host, port, sp_arg_int(&args, "count", 1));
#ifndef SP_HEADLESS
    if (!strcmp(verb, "join") && host) return sp_client_run(g, host, port, &args);
    if (!*verb && !sp_arg(&args, "help", NULL)) return sp_client_run(g, NULL, port, &args);
#endif
    return usage(g, argv[0]);
}
