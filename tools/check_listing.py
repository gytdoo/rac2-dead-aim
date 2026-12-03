#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""openrac-listing.json, which OpenRAC's mod index reads from the default branch for the mod's
page: it is JSON, and every picture it names is in this repository (or is one of the index's own
copies, index/media/rac2-dead-aim/...). A picture that is missing would only be left off the page,
silently.

    python3 tools/check_listing.py
"""
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
media = json.loads((ROOT / "openrac-listing.json").read_text(encoding="utf-8")).get("media", {})
named = [media.get("icon"), media.get("banner")] + [shot.get("src") for shot in media.get("screenshots", [])]
missing = [src for src in named if src and not src.startswith("index/media/rac2-dead-aim/") and not (ROOT / src).is_file()]
for src in missing:
    print(f"::error::openrac-listing.json names {src}, which is not in the repository")
print(f"{len([s for s in named if s])} pictures named, {len(missing)} missing")
sys.exit(1 if missing else 0)
