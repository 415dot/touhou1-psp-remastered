#!/usr/bin/env bash
# Builds dist/TH01PSP/EBOOT.PBP. Run inside Ubuntu (WSL).
set -euo pipefail
cd "$(dirname "$0")"
export PSPDEV="${PSPDEV:-$HOME/pspdev}"
export PATH="$PATH:$PSPDEV/bin"
mkdir -p build dist/TH01PSP build/scripted build/menus

./test.sh

# The other builds are the same program playing by itself, for run_ppsspp.ps1.
build_psp() {
	psp-cmake -S . -B "build/$1" -DCMAKE_BUILD_TYPE=Release -DSCRIPTED_INPUT="$2" > "build/$1.log"
	cmake --build "build/$1" -j"$(($(nproc) / 3))" >> "build/$1.log" 2>&1
}
jobs=()
build_psp psp 0 & jobs+=($!)
build_psp psp_menus 2 & jobs+=($!)
build_psp psp_scripted 1 & jobs+=($!)
failed=0
for job in "${jobs[@]}"; do wait "$job" || failed=1; done
grep -h -A8 -E "warning|error" build/psp.log build/psp_scripted.log build/psp_menus.log || true
[ "$failed" = 0 ]
cp build/psp/EBOOT.PBP dist/TH01PSP/
cp build/psp_scripted/EBOOT.PBP build/scripted/
cp build/psp_menus/EBOOT.PBP build/menus/
if [ -f dist/TH01PSP/TH01.DAT ]; then
	cp dist/TH01PSP/TH01.DAT build/scripted/
	cp dist/TH01PSP/TH01.DAT build/menus/
fi
ls -l dist/TH01PSP/EBOOT.PBP
