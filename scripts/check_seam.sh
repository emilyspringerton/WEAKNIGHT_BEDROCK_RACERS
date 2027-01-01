#!/usr/bin/env bash
# check_seam.sh -- the line between the engine and the game, as a build failure.
#   engine/ includes nothing outside itself and never says a racing word or a war word;
#   racers/ and warforge/ never touch SDL, GL or a socket, reach the engine only by its headers, and never each other.
set -uo pipefail
cd "$(dirname "$0")/.."
bad=0
no() { # no "why" pattern files...
    local why="$1" pat="$2"; shift 2
    if grep -nEi "$pat" "$@"; then echo "SEAM: $why"; bad=1; fi
}
strip() { # code without comments, so a comment may explain where something came from
    for f in "$@"; do gcc -fpreprocessed -dD -E -P "$f" 2>/dev/null | sed "s|^|$f: |"; done
}
no "engine/ includes something outside engine/" '#include "\.\./' engine/*.[ch]
if strip engine/*.[ch] | grep -nEi '\b(race|racer|racers|lap|laps|car|cars|track|rally|gear|rpm|stadium|bedrock|gun|weapon|soldier|tank|helicopter|ticket|warforge)\b'; then
    echo "SEAM: engine/ knows what game it is running"; bad=1
fi
for g in racers warforge; do
no "$g/ reaches past the engine" '#include <(GL|winsock|ws2|sys/socket|arpa|netinet|netdb|windows)|#include "\.\./engine/(sp_net|sp_host|sp_client|sp_font)|\b(gl[A-Z][a-zA-Z]+|SDL_[A-Z][a-zA-Z]+)\(' $g/*.[ch]
no "only main.c may name SDL (Windows needs its entry point)" '#include <SDL' $(ls $g/*.[ch] | grep -v '/main.c$')
done
no "the games know about each other" '#include "\.\./(racers|warforge)/' racers/*.[ch] warforge/*.[ch]
[ "$bad" = 0 ] && echo "seam OK"
exit "$bad"
