/* warforge.c -- WARFORGE, as the engine sees it. */
#include <stdlib.h>
#include "wf_bot.h"
#include "wf_sim.h"
#include "wf_wire.h"
#include "rules/rules.h"
#ifndef SP_HEADLESS
#include "wf_view.h"
#endif

static void *sim_create(const SpArgs *args, uint32_t now) {
    WfSim *s = (WfSim *)calloc(1, sizeof *s);
    if (!s) return NULL;
    s->quiet = sp_arg_int(args, "quiet", 0);
    wf_sim_init(s, (uint32_t)sp_arg_int(args, "seed", 1942), now);
    return s;
}
static void sim_destroy(void *s) { free(s); }
static void sim_join(void *s, int p) { wf_sim_join((WfSim *)s, p); }
static void sim_leave(void *s, int p) { wf_sim_leave((WfSim *)s, p); }
static void sim_command(void *s, int p, const SpCmd *c) { ((WfSim *)s)->man[p].cmd = *c; }
static void sim_tick(void *s, uint32_t now) { wf_sim_tick((WfSim *)s, now); }
static int sim_snapshot(void *s, int p, uint8_t *out, int cap, uint32_t now) { (void)now; return wf_pack((WfSim *)s, p, out, cap); }
static const SpSim SIM = { sim_create, sim_destroy, sim_join, sim_leave, sim_command, sim_tick, sim_snapshot };


const SpGame WARFORGE = {
    .name = "WARFORGE", .version = WF_VERSION, .default_port = 6978, .max_players = WF_PLAYERS,
    .tick_ms = 16, .snapshot_every = 3, .mouse_look = 1, .sim = &SIM, .bot = &WF_BOT,
#ifndef SP_HEADLESS
    .view = &WF_VIEW,
#endif
};
