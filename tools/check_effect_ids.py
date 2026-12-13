#!/usr/bin/env python3
"""Check that effect ids in the web UI match the firmware registry (E3).

Compares <option value="..."> entries of the effect <select id="b1"> in
espAll/data/index.html against the EffectDef ids in
espAll/src/effects_registry.cpp (macro ids such as ANIM_VIDEO_ID are
resolved through anim.h). Fails (exit 1) when:

  * an id present in the HTML is missing from the registry, or
  * a registry id (except the exempt Calibrate=98 / Fill=100, which have
    never been listed in the HTML) is missing from the HTML, or
  * the HTML lists an id twice, or has no effect options at all.

Usage: python3 tools/check_effect_ids.py [--html PATH] [--registry PATH]
       [--anim-header PATH]
"""
import argparse
import re
import sys
from pathlib import Path

EXEMPT_FROM_HTML = {98, 100}  # Calibrate, Fill: intentionally not in the UI


def html_effect_ids(path: Path):
    text = path.read_text(encoding="utf-8")
    select = re.search(
        r'<select[^>]*\bid\s*=\s*"b1"[^>]*>(.*?)</select>', text, re.S | re.I
    )
    if not select:
        raise SystemExit(f"error: no <select id=\"b1\"> found in {path}")
    values = re.findall(r'<option[^>]*\bvalue\s*=\s*"(\d+)"', select.group(1), re.I)
    return [int(v) for v in values]


def macro_ids(path: Path):
    text = path.read_text(encoding="utf-8")
    return {
        name: int(value)
        for name, value in re.findall(r"#define\s+(\w+)\s+(\d+)\b", text)
    }


def registry_effect_ids(path: Path, macros):
    text = path.read_text(encoding="utf-8")
    ids = []
    # EffectDef rows look like: {0, "Run", 20, false, ...} or
    # {ANIM_VIDEO_ID, "Video", 0, true, ...}
    for token in re.findall(r'\{\s*([A-Za-z_][\w]*|\d+)\s*,\s*"[^"]*"', text):
        if token.isdigit():
            ids.append(int(token))
        elif token in macros:
            ids.append(macros[token])
        else:
            raise SystemExit(f"error: cannot resolve effect id token {token!r} in {path}")
    return ids


def main(argv=None):
    root = Path(__file__).resolve().parent.parent
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--html", default=root / "espAll/data/index.html", type=Path)
    ap.add_argument("--registry", default=root / "espAll/src/effects_registry.cpp", type=Path)
    ap.add_argument("--anim-header", default=root / "espAll/src/anim.h", type=Path)
    args = ap.parse_args(argv)

    html_ids = html_effect_ids(args.html)
    registry_ids = registry_effect_ids(args.registry, macro_ids(args.anim_header))

    errors = []
    if not html_ids:
        errors.append("HTML effect select contains no options")
    dupes = sorted({i for i in html_ids if html_ids.count(i) > 1})
    if dupes:
        errors.append(f"duplicate option values in HTML: {dupes}")
    html_set, registry_set = set(html_ids), set(registry_ids)
    unknown_in_html = sorted(html_set - registry_set)
    if unknown_in_html:
        errors.append(f"HTML ids missing from effects_registry.cpp: {unknown_in_html}")
    missing_in_html = sorted(registry_set - html_set - EXEMPT_FROM_HTML)
    if missing_in_html:
        errors.append(
            f"registry ids missing from HTML (exempt {sorted(EXEMPT_FROM_HTML)}): {missing_in_html}"
        )

    if errors:
        for err in errors:
            print(f"FAIL: {err}", file=sys.stderr)
        return 1
    print(
        f"OK: {len(html_set)} HTML effect ids match registry "
        f"({len(registry_set)} registered, exempt from HTML: {sorted(registry_set & EXEMPT_FROM_HTML)})"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
