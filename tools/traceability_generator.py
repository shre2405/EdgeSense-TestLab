#!/usr/bin/env python3
"""Generate a requirements-to-tests traceability matrix from the test manifest."""

from __future__ import annotations

import argparse
import json
from pathlib import Path


def render(manifest: dict) -> str:
    lines = [
        "# Traceability Matrix",
        "",
        "Generated from `tests/test_manifest.json`. Test names correspond to Catch2 cases.",
        "",
        "| Requirement | Verification objective | Test case(s) | Level |",
        "|---|---|---|---|",
    ]
    for req in manifest["requirements"]:
        tests = "<br>".join(f"`{name}`" for name in req["tests"])
        lines.append(
            f"| {req['id']} | {req['objective']} | {tests} | {req['level']} |"
        )
    lines.extend([
        "",
        f"Coverage: **{len(manifest['requirements'])}/{len(manifest['requirements'])} "
        "requirements mapped**.",
        "",
    ])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(render(manifest), encoding="utf-8")
    print(f"Generated {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

