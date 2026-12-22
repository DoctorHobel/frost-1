#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Packt den ganzen Quellcode samt Plattform (base/ mit felucca-bsp und den Patches) in ein ZIP. So lässt sich FROST-1 auch dann
# noch bauen, wenn fm1-base nicht mehr auf GitHub liegt. Es fehlen nur JieLis Toolchain und SDK (nicht frei weiterzugeben).
#   tools/source_zip.sh VERSION AUSGABE.zip
set -e
cd "$(dirname "$0")/.."
[ -f base/tools/build.py ] || sh tools/get_base.sh
out=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
tmp=$(mktemp -d); name="FROST-1-$1-source"; mkdir -p "$tmp/$name"
git archive HEAD | tar -x -C "$tmp/$name"
tar -c --exclude=.git --exclude=__pycache__ --exclude=node_modules base | tar -x -C "$tmp/$name"
rm -f "$out"
(cd "$tmp" && zip -q -r -X "$out" "$name")
rm -rf "$tmp"
echo "source_zip.sh: $out"
