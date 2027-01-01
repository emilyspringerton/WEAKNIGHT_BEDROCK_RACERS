/* sp_args.h -- "--key value" options, from a command line or from a game's menu. */
#ifndef SP_ARGS_H
#define SP_ARGS_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SP_ARGS_MAX 16
typedef struct { int n; char key[SP_ARGS_MAX][24]; char val[SP_ARGS_MAX][128]; } SpArgs;

static inline const char *sp_arg(const SpArgs *a, const char *key, const char *fallback) {
    for (int i = 0; a && i < a->n; i++) if (!strcmp(a->key[i], key)) return a->val[i];
    return fallback;
}
static inline int sp_arg_int(const SpArgs *a, const char *key, int fallback) {
    const char *v = sp_arg(a, key, NULL);
    return v && *v ? atoi(v) : fallback;
}
static inline void sp_arg_set(SpArgs *a, const char *key, const char *val) {
    int i = 0;
    while (i < a->n && strcmp(a->key[i], key)) i++;
    if (i == SP_ARGS_MAX) return;
    if (i == a->n) a->n++;
    snprintf(a->key[i], sizeof a->key[i], "%s", key);
    snprintf(a->val[i], sizeof a->val[i], "%s", val);
}
static inline void sp_arg_set_int(SpArgs *a, const char *key, int v) {
    char b[16]; snprintf(b, sizeof b, "%d", v); sp_arg_set(a, key, b);
}
/* "--key value", or "--flag" on its own (value "1"). Everything else is ignored. */
static inline void sp_args_parse(SpArgs *a, int argc, char **argv) {
    for (int i = 0; i < argc; i++) {
        if (strncmp(argv[i], "--", 2)) continue;
        int has = i + 1 < argc && strncmp(argv[i + 1], "--", 2);
        sp_arg_set(a, argv[i] + 2, has ? argv[i + 1] : "1");
        if (has) i++;
    }
}
#endif
