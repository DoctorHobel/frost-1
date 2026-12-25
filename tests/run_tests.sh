#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Die Tests ohne Gerät, im Host-Simulator von fm1-base:
#   1. Einzeltests der Engine (tests/unit.c)
#   2. Rundgang durch alle Seiten und der Logo-Generator, mit Bildern in app/build/host/
#   3. Bedienung, Album, Songwechsel (tests/bedienung.py), Speichern jeweils in einem neuen Prozess
#   4. Zufallsbedienung: die Engine unter ASan/UBSan (tests/fuzz.c), die ganze App (tests/monkey.py)
#   5. Hör-Audit (tests/audit.py): Pegel, Stille, Übersteuerung, Klangfarbe, Effekte, Speichern
#   6. Rechenlast-Wächter (tests/cost.py): Callgrind gegen tests/cost_ref.json, höchstens +10 %
# Ein Fehler bricht ab. Was ausgelassen wurde (kein Valgrind), steht am Ende.
#   sh tests/run_tests.sh
set -e
cd "$(dirname "$0")/.."
[ -f base/tools/build.py ] || sh tools/get_base.sh
PY="${PYTHON:-python3}"
"$PY" -c 'import numpy' 2>/dev/null || "$PY" -m pip install -q numpy

echo "== tests/identity.py"
"$PY" tests/identity.py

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

echo "== tests/bedienung.py"
"$PY" tests/bedienung.py

echo "== tests/fuzz.c, tests/monkey.py"
cc -g -O1 -ffp-contract=off -fsanitize=address,undefined,float-divide-by-zero -fno-sanitize-recover=all -w -DEN_HOST -Iapp/dsp -Ibase/include -o app/build/fuzz tests/fuzz.c -lm
app/build/fuzz 40 1500
"$PY" tests/monkey.py 6

echo "== tests/audit.py"
"$PY" tests/audit.py app/build/audit | tee app/build/audit.txt
grep -q ", 0 Befunde" app/build/audit.txt || { echo "run_tests.sh: das Hör-Audit hat Befunde"; exit 1; }

echo "== tests/cost.py"
rc=0; "$PY" tests/cost.py || rc=$?
if [ "$rc" = 77 ]; then echo "run_tests.sh: bestanden, aber die Rechenlast wurde NICHT gemessen"; exit 0; fi
[ "$rc" = 0 ] || exit "$rc"
echo "run_tests.sh: alles bestanden"
