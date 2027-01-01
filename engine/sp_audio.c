#include "sp_audio.h"
#include <math.h>
#include <SDL2/SDL.h>

static SDL_AudioDeviceID g_dev;
static const SpView *g_v;
static void *g_view;

static void callback(void *u, Uint8 *out, int bytes) {
    (void)u;
    int frames = bytes / (int)(2 * sizeof(float));
    float *lr = (float *)(void *)out;
    SDL_memset(out, 0, (size_t)bytes);
    g_v->mix(g_view, lr, frames);
    for (int i = 0; i < frames * 2; i++) lr[i] = tanhf(lr[i]);         /* however many voices: never a hard clip */
}
int sp_audio_open(const SpView *v, void *view) {
    SDL_AudioSpec want;
    if (!v->mix || SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    SDL_zero(want);
    want.freq = SP_AUDIO_RATE; want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 512; want.callback = callback;
    g_v = v; g_view = view;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);              /* SDL converts to whatever the device likes */
    if (g_dev) SDL_PauseAudioDevice(g_dev, 0);
    return g_dev != 0;
}
void sp_audio_close(void) { if (g_dev) SDL_CloseAudioDevice(g_dev); g_dev = 0; }
void sp_audio_lock(void) { if (g_dev) SDL_LockAudioDevice(g_dev); }
void sp_audio_unlock(void) { if (g_dev) SDL_UnlockAudioDevice(g_dev); }
