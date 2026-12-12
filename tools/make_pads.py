#!/usr/bin/env python3
"""The menu's controller models (src/pad_models.hpp): each built from its measurements (tools/pad_*.py:
our own models, drawn by the mod as holograms) and written out as tables.

    python3 tools/make_pads.py [OUT_HEADER]      (needs numpy and shapely)
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pad_dualsense  # noqa: E402
import pad_dualshock3  # noqa: E402
import pad_dualshock4  # noqa: E402
import pad_keyboard  # noqa: E402
import pad_model  # noqa: E402
import pad_mouse  # noqa: E402
import pad_steamcontroller  # noqa: E402
import pad_steamdeck  # noqa: E402
import pad_switchpro  # noqa: E402
import pad_xbox  # noqa: E402
import pad_xbox360  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]


def main():
    out_path = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "src/pad_models.hpp"
    out = ["// SPDX-License-Identifier: GPL-3.0-or-later",
           "// Dead Aim: the menu's controller models (our own, built from measurements by tools/make_pads.py:",
           "// change them there, not here). Millimeters times 100; x right, y up, z toward the player.",
           "#pragma once", "", "#include <cstdint>", "", "namespace padmesh {",
           "// The controls a model names its parts by.",
           "enum Control : std::uint8_t {"]
    names = ["k" + "".join(w.capitalize() for w in c.replace("stick", "_stick").replace("dup", "d_up").replace("dright", "d_right")
                           .replace("ddown", "d_down").replace("dleft", "d_left").split("_")) for c in pad_model.CONTROLS]
    out.append("    " + ", ".join(names) + ", kControlCount")
    out += ["};",
            "// The most parts a model has: its controls, then its own (a keyboard's keys, by OpenRAC's names).",
            "constexpr int kPartMax = 128;",
            "enum PartKind : std::uint8_t { kPartNone, kPartButton, kPartStick, kPartTrigger };",
            "enum LineKind : std::uint8_t { kLineCrease, kLineSign, kLineSeam, kLineDetail, kLineFoot, kLineLight };",
            "// A face: three or four corners (the last repeated for three), counter-clockwise seen from outside,",
            "// a normal a corner; `fixed`: with its part's place, but neither moving nor lighting with it.",
            "struct Face { std::uint16_t v[4], n[4]; std::uint8_t part, fixed; };",
            "// An edge two faces share: the outline runs along it when one of them looks away.",
            "struct Edge { std::uint16_t a, b, f0, f1; };",
            "// A line drawn on the model: `count` points from `first`; flags: 1 it has a normal (hidden when",
            "// that looks away), 2 fixed.",
            "struct Line { std::uint16_t first, count; std::int8_t n[3]; std::uint8_t part, kind, flags; };",
            "// A control: where it turns or is pressed from, the way it faces, where a label points.",
            "struct Part { std::uint8_t kind; float pivot[3], axis[3], anchor[3]; };",
            "struct Mesh {",
            "    const std::int16_t (*verts)[3]; int vert_count;",
            "    const std::int8_t (*normals)[3]; int normal_count;",
            "    const Face* faces; int face_count;",
            "    const Edge* edges; int edge_count;",
            "    const std::int16_t (*line_pts)[3]; const Line* lines; int line_count;",
            "    const Part* parts;",
            "    int part_count;  // kControlCount, or more: its own parts after the controls",
            "    const char* const* names;  // every part's name, for a model with parts of its own (else none)",
            "    float unit;  // millimeters a vertex unit",
            "};", ""]
    models = [m.build() for m in (pad_dualsense, pad_xbox, pad_switchpro, pad_dualshock4, pad_dualshock3, pad_xbox360,
                                   pad_steamcontroller, pad_steamdeck, pad_keyboard)]
    models += pad_mouse.build_both()
    for model in models:
        assert len(pad_model.CONTROLS) + len(model.extra) <= 128, model.name
        packed = pad_model.pack(model)
        pad_model.write(packed, out)
        print(f"{packed['name']}: {len(packed['pos'])} vertices, {len(packed['normals'])} normals, {len(packed['faces'])} faces, "
              f"{len(packed['edges'])} edges, {len(packed['lines'])} lines ({len(packed['line_pts'])} points)")
    out.append("}  // namespace padmesh")
    out_path.write_text("\n".join(out) + "\n")
    print(out_path, out_path.stat().st_size, "bytes")


if __name__ == "__main__":
    main()
