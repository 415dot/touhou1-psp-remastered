#!/usr/bin/env bash
# Builds and runs the tests on the PC, with checks for memory mistakes. Run
# inside Ubuntu (WSL). All tests run at the same time, and all results are shown.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
data=dist/TH01PSP/TH01.DAT

test_flags=(-std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover)
build_test() {
	g++ "${test_flags[@]}" "tests/$1.cpp" "${@:2}" -o "build/$1"
}
small_test() {
	build_test "$@" && "./build/$1"
}
# One run for each difficulty.
play_test() {
	build_test play_test src/data_file.cpp src/clip.cpp src/game/*.cpp || return 1
	local runs=() failed=0
	for rank in 0 1 2 3; do
		./build/play_test "$data" "$rank" > "build/play_test_$rank.log" 2>&1 & runs+=($!)
	done
	for run in "${runs[@]}"; do wait "$run" || failed=1; done
	cat build/play_test_[0-3].log
	return "$failed"
}
mixer_test() {
	build_test mixer_test src/data_file.cpp src/clip.cpp src/mixer.cpp &&
		./build/mixer_test "$data"
}

jobs=()
logs=()
start() {
	local log="build/$1.log"
	"${@:2}" > "$log" 2>&1 & jobs+=($!)
	logs+=("$log")
}
start frame_pacer small_test frame_pacer_test
start button_gate small_test button_gate_test
start data_file small_test data_file_test src/data_file.cpp src/clip.cpp
start save small_test save_test src/save.cpp
start mixer mixer_test
start game small_test game_test src/game/*.cpp
start play play_test
failed=0
for job in "${jobs[@]}"; do wait "$job" || failed=1; done
cat "${logs[@]}"
[ "$failed" = 0 ] && echo "all tests ok"
exit "$failed"
