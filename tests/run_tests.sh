#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Die Tests ohne Gerät, im Host-Simulator von fm1-base:
#   1. Einzeltests der Engine (tests/unit.c)
#   2. Rundgang durch alle Seiten und der Logo-Generator, mit Bildern in app/build/host/
#   3. Hör-Audit (tests/audit.py): Pegel, Stille, Übersteuerung, Klangfarbe, Effekte, Speichern
#   4. Rechenlast-Wächter (tests/cost.py): Callgrind gegen tests/cost_ref.json, höchstens +10 %
# Ein Fehler bricht ab.
#   sh tests/run_tests.sh
set -e
cd "$(dirname "$0")/.."
[ -f base/tools/build.py ] || sh tools/get_base.sh
PY="${PYTHON:-python3}"
"$PY" -c 'import numpy' 2>/dev/null || "$PY" -m pip install -q numpy

echo "== tests/unit.c"
mkdir -p app/build
cc -O2 -DEN_HOST -Iapp/dsp -Ibase/include -o app/build/unit tests/unit.c -lm
app/build/unit

"$PY" base/tools/build.py app --host
HOST=app/build/host/frost_host
for t in tests/tour.txt tests/logos.txt; do
    echo "== $t"
    "$HOST" "$t" app/build/host
done

echo "== tests/audit.py"
"$PY" tests/audit.py app/build/audit | tee app/build/audit.txt
grep -q ", 0 Befunde" app/build/audit.txt || { echo "run_tests.sh: das Hör-Audit hat Befunde"; exit 1; }

echo "== tests/cost.py"
"$PY" tests/cost.py
echo "run_tests.sh: alles bestanden"
