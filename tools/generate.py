#!/usr/bin/env python3
"""Render Boxsmarchy's application configs from palette.toml and tools/templates."""

import argparse
import json
import re
import sys
import tomllib
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TEMPLATES = ROOT / "tools/templates"
ANSI = ("red", "green", "yellow", "blue", "magenta", "cyan")
TOKEN = re.compile(r"{{\s*([a-z0-9_.]+)\s*}}")


def load_colors():
    palette = tomllib.loads((ROOT / "palette.toml").read_text())
    colors = {}
    for group, entries in palette.items():
        if not isinstance(entries, dict):
            raise ValueError(f"palette.toml: put {group} inside a color group")
        for name, value in entries.items():
            if not isinstance(value, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", value):
                raise ValueError(f"palette.toml: {group}.{name} must be #rrggbb")
            key = name if group == "omarchy" else f"{group}.{name}"
            colors[key] = value

    # Match Omarchy's default 20% tint, rounded to the nearest sRGB byte.
    for name in ANSI:
        rgb = bytes.fromhex(colors[name][1:])
        bright = bytes(round((4 * channel + 255) / 5) for channel in rgb)
        colors[f"bright_{name}"] = "#" + bright.hex()
    return colors


def render(colors):
    files = {}
    for template in sorted(TEMPLATES.rglob("*.tpl")):
        target = template.relative_to(TEMPLATES).with_suffix("")
        content = TOKEN.sub(lambda m: colors[m[1]], template.read_text())
        if "{{" in content:
            raise ValueError(f"{template}: unresolved placeholder")
        if target.suffix == ".toml":
            tomllib.loads(content)
        elif target.suffix == ".json":
            json.loads(content)
        files[target] = content

    logo = (ROOT / "sources/omarchy-logo-original.svg").read_text()
    files[Path("logo.svg")] = logo.replace('fill="#000"', f'fill="{colors["accent"]}"')
    files[Path("assets/icon.svg")] = files[Path("icon.svg")]
    return files


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="report stale files without writing")
    args = parser.parse_args()
    try:
        files = render(load_colors())
    except (KeyError, ValueError) as error:
        sys.exit(f"Cannot generate theme: {error}")

    stale = []
    for name, content in files.items():
        path = ROOT / name
        if path.is_file() and path.read_text() == content:
            continue
        if args.check:
            stale.append(str(name))
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(content)
            print(f"Generated {name}")
    if stale:
        sys.exit(f"Out of date: {', '.join(stale)}. Run python3 tools/generate.py")


if __name__ == "__main__":
    main()
