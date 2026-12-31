#!/usr/bin/env bash
# Builds and runs the tests on the PC, with checks for memory mistakes. Run
# inside Ubuntu (WSL). All tests run at the same time, and all results are shown.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
data=dist/TH01PSP/TH01.DAT
# Without the converted game, only the parts that need it are left out.
real_data=()
[ -f "$data" ] && real_data=("$data")

test_flags=(-std=c++17 -O1 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover)
build_test() {
	g++ "${test_flags[@]}" "tests/$1.cpp" "${@:2}" -o "build/$1"
}
small_test() {
	build_test "$@" && "./build/$1"
}
# One run for each implemented scene and difficulty.
play_test() {
	build_test play_test src/data_file.cpp src/clip.cpp src/game/*.cpp || return 1
	local runs=() failed=0 logs=()
	for scene in 0 1 2 3 4 5 6; do
		for rank in 0 1 2 3; do
			local log="build/play_test_s${scene}_r${rank}.log"
			logs+=("$log")
			./build/play_test "$data" "$rank" "$scene" > "$log" 2>&1 & runs+=($!)
		done
	done
	for run in "${runs[@]}"; do wait "$run" || failed=1; done
	cat "${logs[@]}"
	return "$failed"
}
# One whole run for each route.
run_test() {
	build_test run_test src/data_file.cpp src/clip.cpp src/game/*.cpp || return 1
	./build/run_test "$data" 1 & local makai=$!
	./build/run_test "$data" 2 & local jigoku=$!
	local failed=0
	wait "$makai" || failed=1
	wait "$jigoku" || failed=1
	return "$failed"
}
data_file_test() {
	build_test data_file_test src/data_file.cpp src/clip.cpp &&
		./build/data_file_test "${real_data[@]}"
}
mixer_test() {
	build_test mixer_test src/data_file.cpp src/clip.cpp src/mixer.cpp &&
		./build/mixer_test "${real_data[@]}"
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
start data_file data_file_test
start save small_test save_test src/save.cpp
start mixer mixer_test
start game small_test game_test src/game/*.cpp
start play play_test
start run run_test
failed=0
for job in "${jobs[@]}"; do wait "$job" || failed=1; done
cat "${logs[@]}"
[ "$failed" = 0 ] && echo "all tests ok"
exit "$failed"
