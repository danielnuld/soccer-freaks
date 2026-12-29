#!/bin/bash
# Everything a change has to pass on a PC with Linux and gcc: all the tests, that the game plays, draws and shows its
# menus as in tests/expected, and formatting. See tests/README.md.
# Usage: tools/check.sh [--update]     --update: accept what the game does now as the expected results
#        FREAK=folder of the engine
set -e
cd "$(dirname "$0")/.."
export FREAK=${FREAK:-../freak-engine}
export LC_ALL=C
update=
[ "$1" = --update ] && update=yes

export out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir "$out"/{obj,bin,log,shots0,shots1,shots2}
jobs=$(nproc)

# ---- building ----

# -ffp-contract=off: the same floating point on every PC.
export CFLAGS="-std=gnu11 -O2 -ffp-contract=off -Itests/ps2 -Isrc -I$FREAK/include"
export TEST_WARNINGS="-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Werror"
export SANITIZE="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined"
export LINK="-lm -Wl,-z,noexecstack"

# The Makefile is the one that shows the warnings of the game.
compile() {
    extra=
    case $1 in
    src/main.c) extra=-Dmain=game_main ;;
    esac
    object=${1//..\//}
    gcc $CFLAGS -w $extra -c "$1" -o "$out/obj/${object//\//_}.o"
}

# Each test takes from the library only what it does not replace itself.
link_test() {
    name=$(basename "$1" .c)
    extra=
    [ "$name" = test_mod ] && extra="$SANITIZE src/mod.c src/teams.c src/texts.c"
    gcc $CFLAGS $TEST_WARNINGS "$1" $extra "$out/libgame.a" -o "$out/bin/$name" $LINK
}

# What draws and what sounds only make sense on the console; the engine's pads and saves also run here.
sources="$(find src -name '*.c' ! -name sound.c ! -path 'src/render/*') $FREAK/src/pad.c $FREAK/src/save.c"

# ---- running ----

# run <name> <test> [arguments]: quiet unless it fails.
run() {
    name=$1 test=$2
    shift 2
    start=$SECONDS
    if "$out/bin/$test" "$@" >"$out/log/$name" 2>&1; then
        echo "  $name: $((SECONDS - start)) s"
    else
        echo "FAILED $name (exit status $?):"
        tail -n 30 "$out/log/$name"
        return 1
    fi
}
export -f compile link_test run

# The longest first, so that nothing long is left alone at the end.
list_tests() {
    echo "rules-0 test_rules 0"
    echo "powers test_powers"
    echo "match-replay test_match replay"
    echo "pace test_pace"
    echo "rules-4 test_rules 4"
    echo "rebounds test_rebounds"
    echo "keeper test_keeper"
    for part in 3 2 1 5; do echo "rules-$part test_rules $part"; done
    echo "bench test_bench"
    echo "feet test_feet"
    for scenario in 0 1 2 3 4; do echo "drawing-$scenario test_drawing $scenario"; done
    for match in $(seq 0 23); do echo "digest-$match digest $match $((match + 1))"; done
    echo "powers-wall test_powers wall"
    echo "scenes test_scenes"
    echo "save test_save"
    echo "mod test_mod"
    for language in 0 1 2; do echo "ui-$language test_ui $out/shots$language $language $((language % 2))"; done
    echo "teams test_teams"
    echo "trophies test_trophies"
    echo "sound test_sound"
}

# ---- expected results ----

# One line a minute and the last one: each digest covers everything before it.
summarize_match() {
    awk '/^==/ { print last; print; next } $2 % 60 == 0 { print } { last = $0 }' "$out/log/digest-$1"
}

collect_results() {
    mkdir "$out/results"
    for match in $(seq 0 23); do summarize_match "$match"; done >"$out/results/digest.txt"
    for scenario in 0 1 2 3 4; do
        echo "scenario $scenario"
        grep -E '^ *[0-9]+ [0-9a-f]{16}|^end' "$out/log/drawing-$scenario"
    done >"$out/results/drawing.txt"
    (cd "$out/shots0" && cksum -- *.ppm) >"$out/results/ui.txt"
    cp "$out/log/keeper" "$out/results/keeper.txt"
    cp "$out/log/pace" "$out/results/pace.txt"
}

compare_results() {
    for file in "$out"/results/*; do
        name=$(basename "$file")
        diff "tests/expected/$name" "$file" >"$out/difference" && continue
        echo "DIFFERENT from tests/expected/$name:"
        head -n 10 "$out/difference"
        failed=yes
    done
}

# ---- formatting ----

check_format() {
    files=$(find src tests -name '*.[ch]' ! -path 'src/data/*' | sort)
    for file in $files; do
        clang-format --dry-run -Werror "$file" 2>/dev/null && continue
        echo "not formatted: $file"
        failed=yes
    done
}

# ---- all of it ----

failed=
echo "building"
echo $sources | tr ' ' '\n' | xargs -P "$jobs" -I{} bash -c 'compile {}'
ar rcs "$out/libgame.a" "$out"/obj/*.o
ls tests/*.c | xargs -P "$jobs" -I{} bash -c 'link_test {}'

echo "running the tests"
# These use every processor by themselves.
run match-levels test_match levels || failed=yes
run match-season test_match season || failed=yes
list_tests | xargs -P "$jobs" -I{} bash -c 'run {}' || failed=yes

collect_results
if [ -n "$update" ]; then
    mkdir -p tests/expected
    cp "$out"/results/* tests/expected/
    echo "tests/expected updated: look at the difference before committing it"
else
    compare_results
fi
check_format
[ -z "$failed" ] || exit 1
echo "all checks passed"
