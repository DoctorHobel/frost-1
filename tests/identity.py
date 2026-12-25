#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 DoctorHobel (FROST-1)
# Die Paket-Identität: Jedes Release muss mit FM-1_6600 beginnen. thefirmwarehub.com lehnte 1.0 (FM-1_66010000) ab, weil
# FM-1_6601.... dort der Firmware J6 gehört, und bot wieder 0.6-beta an (25.12.2026).
#   python3 tests/identity.py [PAKET.fwsc VERSION]
import re, sys
from pathlib import Path
sys.path.insert(0, "base/tools")
import build, make_site

conf = make_site.read_conf(Path("app/fm1.toml"))
bad = 0


def ident(version):
    v = [int(x) for x in re.sub("-.*", "", version).split(".")] + [0, 0]
    return conf["id_prefix"] + build.release_digits(*v[:3], conf.get("id_compact"))


def check(what, got, want):
    global bad
    ok = got == want
    bad += not ok
    print(f"{'OK  ' if ok else 'FAIL'} [Identität] {what}: {got}" + ("" if ok else f", erwartet {want}"))


if len(sys.argv) > 2:                    # ein gebautes Paket
    check(f"Paket {sys.argv[2]}", make_site.product_of(Path(sys.argv[1]).read_bytes()), ident(sys.argv[2]))
for version, want in (("0.6-beta", "FM-1_66000600"), ("0.9.2-beta", "FM-1_66000902"), ("1.0.1", "FM-1_66001001"),
                      ("1.1", "FM-1_66001100"), ("2.3.4", "FM-1_66002304")):
    check(version, ident(version), want)
sys.exit(bad > 0)
