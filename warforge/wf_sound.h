/* wf_sound.h -- a battle out of noise and sine: bangs that die away, and motors that do not. No samples, no SDL, no clock. */
#ifndef WF_SOUND_H
#define WF_SOUND_H
#include <math.h>
#include <stdint.h>
#include <string.h>

#define WF_BANGS 28
#define WF_MOTORS 4
#define WF_RATE 22050.0f

typedef struct { float env, decay, noise, tone, hz, slide, low, state, l, r; int wait; uint32_t rng; double phase; } WfBang;
typedef struct { float hz, hz_to, gain, gain_to, pan, pan_to, chop, rough; double phase, blade; float low; uint32_t rng; } WfMotor;
typedef struct { WfBang bang[WF_BANGS]; WfMotor motor[WF_MOTORS]; int next; } WfSound;

/* noise and tone 0..1, decay in seconds to a third, low 0..1 how muffled (1 = bright), wait in seconds: sound is slow */
static inline void wf_bang(WfSound *s, float gain, float pan, float noise, float tone, float hz, float slide, float decay, float low, float wait) {
    WfBang *b = &s->bang[s->next];
    if (gain < 0.004f) return;
    s->next = (s->next + 1) % WF_BANGS;
    memset(b, 0, sizeof *b);
    b->env = gain; b->decay = expf(-1.1f / (decay * WF_RATE));
    b->noise = noise; b->tone = tone; b->hz = hz; b->slide = slide / WF_RATE; b->low = low;
    b->l = pan > 0.0f ? 1.0f - pan : 1.0f; b->r = pan < 0.0f ? 1.0f + pan : 1.0f;
    b->wait = (int)(wait * WF_RATE);
    b->rng = 2463534242u + (uint32_t)s->next * 7919u;
}
static inline float wf_hiss(uint32_t *r) { *r = *r * 1664525u + 1013904223u; return (float)((*r >> 9) & 0x7fff) / 16383.5f - 1.0f; }

static inline void wf_sound_mix(WfSound *s, float *lr, int frames) {
    for (int k = 0; k < WF_BANGS; k++) {
        WfBang *b = &s->bang[k];
        for (int i = 0; i < frames && b->env > 0.0008f; i++) {
            if (b->wait > 0) { b->wait--; continue; }
            b->phase += (double)b->hz / WF_RATE;
            if (b->phase >= 1.0) b->phase -= 1.0;
            b->hz = fmaxf(b->hz + b->slide, 20.0f);
            b->state += (wf_hiss(&b->rng) - b->state) * b->low;
            float v = (b->state * b->noise * (1.0f + (1.0f - b->low) * 2.0f) + sinf((float)b->phase * 6.2831853f) * b->tone) * b->env;
            b->env *= b->decay;
            lr[i * 2] += v * b->l; lr[i * 2 + 1] += v * b->r;
        }
    }
    for (int k = 0; k < WF_MOTORS; k++) {
        WfMotor *m = &s->motor[k];
        if (m->gain < 0.001f && m->gain_to < 0.001f) continue;
        for (int i = 0; i < frames; i++) {
            m->hz += (m->hz_to - m->hz) * 0.0006f; m->gain += (m->gain_to - m->gain) * 0.0008f; m->pan += (m->pan_to - m->pan) * 0.0008f;
            m->phase += (double)m->hz / WF_RATE;
            if (m->phase >= 2.0) m->phase -= 2.0;
            m->blade += 11.0 / WF_RATE;
            if (m->blade >= 1.0) m->blade -= 1.0;
            float p = (float)m->phase * 6.2831853f, v = sinf(p) * 0.6f + sinf(p * 0.5f) * 0.5f + sinf(p * 2.0f) * 0.3f + sinf(p * 3.0f) * 0.18f;
            m->low += (wf_hiss(&m->rng) - m->low) * 0.18f;
            v += m->low * m->rough * 1.6f;
            if (m->chop > 0.0f) v *= 1.0f - m->chop + m->chop * 2.0f * fmaxf(0.0f, 1.0f - (float)m->blade * 3.0f);       /* rotor blades */
            v *= m->gain * 0.4f;
            lr[i * 2] += v * (m->pan > 0.0f ? 1.0f - m->pan : 1.0f); lr[i * 2 + 1] += v * (m->pan < 0.0f ? 1.0f + m->pan : 1.0f);
        }
    }
}
#endif
