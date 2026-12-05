#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Jaroslaw Kollar (FROST-1)
# Holt die Plattform: fm1-base (Charles Vestal) mit felucca-bsp (Leo Kuroshita) nach base/, in genau der Version,
# mit der FROST-1 entwickelt und getestet ist. Danach die kleinen Änderungen aus patches/ (MPL-2.0, offen gelegt).
#   tools/get_base.sh
set -e
cd "$(dirname "$0")/.."
FM1_BASE_URL="https://github.com/charlesvestal/fm1-base"
FM1_BASE_COMMIT="3ae2a65ddd02e15bf9ce925b5a7136d5d207ee25"   # 2026-11-06; darin felucca-bsp f878800

if [ -f base/tools/build.py ]; then
    echo "get_base.sh: base/ ist schon da"
    exit 0
fi
rm -rf base
git clone -q "$FM1_BASE_URL" base
git -C base checkout -q "$FM1_BASE_COMMIT"
git -C base submodule update -q --init --recursive
for p in patches/*.patch; do
    [ -f "$p" ] || continue
    git -C base apply "../$p"
    echo "get_base.sh: $p angewendet"
done
echo "get_base.sh: fm1-base $FM1_BASE_COMMIT in base/"
