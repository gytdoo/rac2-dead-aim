#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 the OpenRAC contributors
"""The OpenRAC mod SDK that sdk.lock pins, into .sdk/.

    python3 tools/fetch_sdk.py [--from ZIP]

downloads sdk.lock's url (or takes a local archive with --from), checks it against sdk.lock's
sha256, and unpacks it as .sdk/openrac-mod-sdk-<version>/, which CMakeLists.txt finds. An SDK
already there of that version and hash is kept. Prints the SDK's folder. Stdlib only.

A lock with no sha256 yet (a repository made from the SDK's template, whose own archive cannot name
its hash) takes the hash the release publishes beside the archive (<url>.sha256) and writes it into
sdk.lock: commit it, and every later build is held to it. This file is the SDK's
(template/tools/fetch_sdk.py, 1.42.2); copy it again when it changes, keeping `download`: Dead Aim's
own addition, which tries a download four times (GitHub's release downloads fail now and then, as
HTTP 618 "jwt:expired"), and exits 1 if the last try fails too.
"""
from __future__ import annotations

import argparse
import hashlib
import http.client
import json
import shutil
import sys
import tempfile
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RETRY_WAITS = (5, 15, 30)  # seconds before the second, third and fourth tries


def download(url: str) -> bytes:
    """`url`'s bytes, tried up to four times; on the last failure, the error and exit 1."""
    for attempt in range(len(RETRY_WAITS) + 1):
        try:
            return urllib.request.urlopen(url, timeout=60).read()
        except (urllib.error.URLError, http.client.HTTPException, OSError) as e:  # (HTTPError is a URLError; one cut short, an HTTPException)
            if attempt == len(RETRY_WAITS):
                print(f"fetch_sdk: {url} could not be downloaded: {e}", file=sys.stderr)
                raise SystemExit(1)
            print(f"fetch_sdk: {url}: {e}; trying again in {RETRY_WAITS[attempt]} s", file=sys.stderr)
            time.sleep(RETRY_WAITS[attempt])
    raise AssertionError("unreachable")


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="source", type=Path, help="a local openrac-mod-sdk-<version>.zip")
    args = ap.parse_args(argv)
    lock = json.loads((ROOT / "sdk.lock").read_text())
    version, want = lock["version"], (lock.get("sha256") or "").lower()
    if not lock.get("url"):
        print("fetch_sdk: sdk.lock pins no release (this is the template from an OpenRAC checkout): "
              "take the template from an SDK archive, whose sdk.lock pins that release", file=sys.stderr)
        return 1
    if not want:
        if args.source:
            print("fetch_sdk: sdk.lock has no sha256 to check a local archive against", file=sys.stderr)
            return 1
        listed = download(lock["url"] + ".sha256").decode().split()
        if not listed or len(listed[0]) != 64:
            print(f"fetch_sdk: {lock['url']}.sha256 gives no SHA-256", file=sys.stderr)
            return 1
        want = listed[0].lower()
        lock["sha256"] = want
        (ROOT / "sdk.lock").write_text(json.dumps(lock, indent=2) + "\n")
        print(f"fetch_sdk: sdk.lock now pins {want}; commit it", file=sys.stderr)
    top = f"openrac-mod-sdk-{version}"
    dest = ROOT / ".sdk"
    stamp = dest / f"{top}.sha256"
    if (dest / top / "cmake").is_dir() and stamp.is_file() and stamp.read_text().strip() == want:
        print(dest / top)
        return 0
    data = args.source.read_bytes() if args.source else download(lock["url"])
    got = hashlib.sha256(data).hexdigest()
    if got != want:
        print(f"fetch_sdk: the SDK's SHA-256 is {got}, sdk.lock pins {want}", file=sys.stderr)
        return 1
    dest.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        archive = Path(tmp) / f"{top}.zip"
        archive.write_bytes(data)
        with zipfile.ZipFile(archive) as z:
            for name in z.namelist():
                if name.startswith("/") or ".." in Path(name).parts or not name.startswith(top + "/"):
                    print(f"fetch_sdk: {name} is outside {top}/", file=sys.stderr)
                    return 1
            z.extractall(tmp)
        shutil.rmtree(dest / top, ignore_errors=True)
        (Path(tmp) / top).rename(dest / top)
    stamp.write_text(want + "\n")
    print(dest / top)
    return 0


if __name__ == "__main__":
    sys.exit(main())
