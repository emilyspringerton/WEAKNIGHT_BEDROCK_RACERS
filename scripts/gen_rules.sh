#!/usr/bin/env bash
# gen_rules.sh GAME [--header] -- regenerate GAME/rules/*.c and rules.h from PARENA. The decisions live in the .prn files; never
# edit what is generated. racers' .prn files are PARENA/stdlib/shankpit/ (SHANKPIT shares them), except the tracks only it has;
# those and warforge's are beside the output. Needs a sibling ../PARENA checkout (or PARENA_DIR). --header rewrites only rules.h.
set -euo pipefail
cd "$(dirname "$0")/.."
game="${1:?racers or warforge}"
parena="${PARENA_DIR:-../PARENA}"
case "$game" in
    racers) mods=(rally_rules race_rules race_tracks racebot_rules rally_audio_rules brr_tracks); src="$parena/stdlib/shankpit" ;;
    warforge) mods=(wf_rules); src="warforge/rules" ;;
    *) echo "no such game: $game" >&2; exit 1 ;;
esac
if [ "${2:-}" != "--header" ]; then
    [ -x "$parena/.parena-bootstrap" ] || make -C "$parena" .parena-bootstrap
    for m in "${mods[@]}"; do
        from="$src/$m.prn"; [ ! -f "$game/rules/$m.prn" ] || from="$game/rules/$m.prn"
        "$parena/.parena-bootstrap" build "$from" -o "$game/rules/$m.c"
    done
fi
guard="$(echo "$game" | tr a-z A-Z)_RULES_H"
{
    echo "/* rules.h -- this game's decisions, as PARENA compiled them. Written by scripts/gen_rules.sh: do not edit. */"
    echo "#ifndef $guard"
    echo "#define $guard"
    for m in "${mods[@]}"; do
        printf '\n/* %s.prn */\n' "$m"
        grep -E '^int [a-z0-9_]+\(.*\) \{$' "$game/rules/$m.c" | sed -e 's/ __attribute__((unused))//g' -e 's/ {$/;/'
    done
    printf '\n#endif\n'
} > "$game/rules/rules.h"
