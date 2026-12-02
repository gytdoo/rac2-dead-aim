#!/usr/bin/env python3
"""The SDL source that sdl.lock pins, into .sdk/ (as fetch_sdk.py does the mod SDK).

    python3 tools/fetch_sdl.py [--from TAR_GZ]

downloads sdl.lock's url (or takes a local archive with --from), checks it against its sha256, and
unpacks it as .sdk/SDL3-<version>/, which CMakeLists.txt builds the gyro reader's part of. One
already there of that version and hash is kept. Prints its folder. Stdlib only.
"""
import argparse
import hashlib
import io
import json
import shutil
import sys
import tarfile
import tempfile
from pathlib import Path

from fetch_sdk import ROOT, download


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--from", dest="source", type=Path, help="a local SDL3-<version>.tar.gz")
    args = ap.parse_args()
    lock = json.loads((ROOT / "sdl.lock").read_text())
    top, want = f"SDL3-{lock['version']}", lock["sha256"].lower()
    dest = ROOT / ".sdk"
    stamp = dest / f"{top}.sha256"
    if (dest / top / "CMakeLists.txt").is_file() and stamp.is_file() and stamp.read_text().strip() == want:
        print(dest / top)
        return 0
    data = args.source.read_bytes() if args.source else download(lock["url"])
    got = hashlib.sha256(data).hexdigest()
    if got != want:
        print(f"fetch_sdl: the archive's SHA-256 is {got}, sdl.lock pins {want}", file=sys.stderr)
        return 1
    dest.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as t:
            for m in t.getmembers():
                if m.name.startswith("/") or ".." in Path(m.name).parts or m.name.split("/")[0] != top:
                    print(f"fetch_sdl: {m.name} is outside {top}/", file=sys.stderr)
                    return 1
            if hasattr(tarfile, "data_filter"):
                t.extractall(tmp, filter="data")
            else:
                t.extractall(tmp)
        shutil.rmtree(dest / top, ignore_errors=True)
        (Path(tmp) / top).rename(dest / top)
    stamp.write_text(want + "\n")
    print(dest / top)
    return 0


if __name__ == "__main__":
    sys.exit(main())
