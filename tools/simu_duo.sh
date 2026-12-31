#!/usr/bin/env bash
# Two simulators that hear each other, each with its own steps for tools/simu_shot.py. For the games for two.
#
#   tools/simu_duo.sh OUT_DIR "STEPS OF THE FIRST" "STEPS OF THE SECOND"
#
# DUO_SECOND=/path/of/another/repository uses its simulator as the second one, such as that of the StopWatch.
# DUO_FIRST_STORAGE and DUO_SECOND_STORAGE are folders to start from, as SIMU_SHOT_STORAGE.
# DUO_RANDOM=NUMBER repeats the same game each time.
# CHAIN_CAPTAIN_SIMU_LINK_LOSS (out of 100) and _LINK_DELAY (milliseconds) make the radio worse.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
second=${DUO_SECOND:-$root}
python=${PYTHON:-$root/.venv/bin/python}
mkdir -p "$1"
out=$(cd "$1" && pwd)
# Short, because the name of a socket has a limit.
link=$(mktemp -d /tmp/duo.XXXXXX)
trap 'rm -rf "$link"' EXIT
export CHAIN_CAPTAIN_SIMU_LINK=$link

run() { # repository, name, storage, steps
    cd "$1"
    if [ -n "${DUO_RANDOM:-}" ]; then
        # Not the same for both: they would have the same address.
        if [ "$2" = first ]; then export CHAIN_CAPTAIN_SIMU_RANDOM=$DUO_RANDOM; else export CHAIN_CAPTAIN_SIMU_RANDOM=$((DUO_RANDOM + 1000)); fi
    fi
    if [ -n "$3" ]; then export SIMU_SHOT_STORAGE=$3; fi
    # shellcheck disable=SC2086
    xvfb-run -a -s "-screen 0 800x600x24" "$python" tools/simu_shot.py "$out/$2" $4 log:log
}
run "$root" first "${DUO_FIRST_STORAGE:-}" "$2" &
first=$!
run "$second" second "${DUO_SECOND_STORAGE:-}" "$3" &
other=$!
wait $first && wait $other
