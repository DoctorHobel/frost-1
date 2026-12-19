#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# FROST-1 im Browser ohne Emscripten (wie ZENITH-1 / HADAL-1): clangs wasm32-Ziel und wasm-ld, die wenigen libc-Teile
# in tools/emu_shim. Die echte App auf dem Simulator von fm1-base (web/emu/emu_web.c) und dessen Seite.
#   tools/build_emu.sh   ->  app/build/emu/ (index.html, worklet.js, app.wasm)
set -e
cd "$(dirname "$0")/.."
[ -f app/build/gen/felucca_font.h ] || sh build.sh --host >/dev/null
G=app/build/gen; O=app/build/emu; mkdir -p $O
CC="${CLANG:-clang}"
FL="--target=wasm32 -O2 -ffp-contract=off -std=gnu99 -nostdlib -w -DPLAT_HOST -DPLAT_WEB -DFM1B_BLE=0 -DFM1B_HEADPHONES=1 -DFM1B_CPU2=1 -Itools/emu_shim -Ibase/host -Ibase/device -Ibase/include -Ibase/lib -Iapp -Iapp/dsp -I$G"
$CC $FL -c app/dsp/frost.c -o $O/frost.o
$CC $FL -fno-builtin -O1 -c tools/emu_shim/libc.c -o $O/libc.o
$CC $FL -Wl,--no-entry -Wl,--export-dynamic -Wl,--initial-memory=33554432 -Wl,-z,stack-size=1048576 \
    -o $O/app.wasm base/web/emu/emu_web.c $O/frost.o $O/libc.o
rm -f $O/*.o
python3 - <<'PY'
import re, shutil
from pathlib import Path
src, out = Path("base/web"), Path("app/build/emu")
page = (src / "emu" / "index.html").read_text()
page = page.replace("{{NAME}}", "FROST").replace("{{ID}}", "frost")
page = page.replace("{{PANEL_JS}}", re.sub(r"^export\s+", "", (src / "fm1panel.js").read_text(), flags=re.M))
(out / "index.html").write_text(page)
shutil.copy(src / "emu" / "worklet.js", out / "worklet.js")
PY
ls -la $O
