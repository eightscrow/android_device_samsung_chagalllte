#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: 2026 eightscrow
# SPDX-License-Identifier: Apache-2.0
#
# libsec-ril.so reads APNs from the old telephony provider path. Point
# both paths at the bind-mounted provider directory (see init.target.rc).

import hashlib
import sys
from pathlib import Path

INPUT_SHA256 = "4782517db3286edba498faccb1fd4ff473eb7f5132ddbaff9cb6ecf97f65eaf9"
OUTPUT_SHA256 = "540d3dd4baf7a2f972f946c353d6dccc74f4c62c53ecb4595b948ae1de0a7cf0"
PATHS = (
    (b"/data/data/com.android.providers.telephony/databases/telephony.db",
     b"/data/misc/radio/telephony/databases/telephony.db"),
    (b"/data/data/com.android.providers.telephony/shared_prefs/preferred-apn.xml",
     b"/data/misc/radio/telephony/shared_prefs/preferred-apn.xml"),
)


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def transform(data):
    digest = sha256(data)
    if digest == OUTPUT_SHA256:
        return data
    if digest != INPUT_SHA256:
        raise ValueError(f"unknown libsec-ril.so (sha256 {digest})")
    for old, new in PATHS:
        old += b"\0"
        data = data.replace(old, new.ljust(len(old), b"\0"))
    if sha256(data) != OUTPUT_SHA256:
        raise ValueError("unexpected libsec-ril.so after patching")
    return data


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: patch-ril-apn-paths.py BLOB")
    path = Path(sys.argv[1])
    before = path.read_bytes()
    after = transform(before)
    if after != before:
        path.write_bytes(after)
