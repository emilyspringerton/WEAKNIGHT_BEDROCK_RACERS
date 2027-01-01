#!/usr/bin/env bash
# gen_rules.sh -- regenerate racers/rules/*.c and rules.h from PARENA/stdlib/shankpit/*.prn. The decisions live there; never
# edit the generated files. Needs a sibling ../PARENA checkout (or PARENA_DIR). `--header` rewrites only rules.h.
set -euo pipefail
cd "$(dirname "$0")/.."
mods=(rally_rules race_rules race_tracks racebot_rules rally_audio_rules)
if [ "${1:-}" != "--header" ]; then
    parena="${PARENA_DIR:-../PARENA}"
    [ -x "$parena/.parena-bootstrap" ] || make -C "$parena" .parena-bootstrap
    for m in "${mods[@]}"; do "$parena/.parena-bootstrap" build "$parena/stdlib/shankpit/$m.prn" -o "racers/rules/$m.c"; done
fi
{
    echo "/* rules.h -- every decision in Bedrock Racers, as PARENA compiled it. Written by scripts/gen_rules.sh: do not edit. */"
    echo "#ifndef RACERS_RULES_H"
    echo "#define RACERS_RULES_H"
    for m in "${mods[@]}"; do
        printf '\n/* %s.prn */\n' "$m"
        grep -E '^int [a-z0-9_]+\(.*\) \{$' "racers/rules/$m.c" | sed -e 's/ __attribute__((unused))//g' -e 's/ {$/;/'
    done
    printf '\n#endif\n'
} > racers/rules/rules.h
