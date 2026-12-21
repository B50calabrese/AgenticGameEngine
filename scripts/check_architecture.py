#!/usr/bin/env python3
"""Enforce AgenticGameEngine 4-layer include DAG, header hygiene, and const/cache invariants."""

import argparse
from pathlib import Path
import re
import sys
from typing import Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parents[1]
INCLUDE_ENGINE = REPO_ROOT / "include" / "engine"
SRC_ENGINE = REPO_ROOT / "src" / "engine"

PACKAGE_LAYERS: Dict[str, int] = {
    # Layer 0: Foundation
    "core": 0,
    "math": 0,
    "platform": 0,
    # Layer 1: Standalone Subsystems (zero ECS dependencies)
    "input": 1,
    "audio": 1,
    "assets": 1,
    "ui": 1,
    "serialization": 1,
    "renderer": 1,
    # Layer 2: ECS & World Systems
    "ecs": 2,
    "physics": 2,
    "scripting": 2,
    "debug": 2,
    # Layer 3: App Runner
    "app": 3,
}

VENDOR_INCLUDE_PATTERNS = (
    "GLFW/",
    "glad/",
    "GL/",
    "imgui",
    "lua.h",
    "lauxlib.h",
    "lualib.h",
    "miniaudio.h",
    "src/",
)

RE_INCLUDE_ENGINE = re.compile(r'^\s*#\s*include\s*"engine/([^/"]+)/([^"]+)"')
RE_INCLUDE_ANY = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
RE_USING_NS = re.compile(r"\busing\s+namespace\b")
RE_CONST_CAST = re.compile(r"\bconst_cast\s*<")
RE_RAW_PTR_STATIC_CACHE = re.compile(
    r"static\s+std::(?:unordered_)?map<\s*const\s+[^,>]*Registry\s*\*"
)

LOC_WARN_THRESHOLD = 500
FORWARDING_MARKER = "@deprecated-forwarding-header"


def strip_comments(line: str, in_block_comment: bool) -> Tuple[str, bool]:
    """Strip C/C++ line and block comments from a single line."""
    out: List[str] = []
    i = 0
    n = len(line)
    while i < n:
        if in_block_comment:
            end = line.find("*/", i)
            if end == -1:
                return "", True
            i = end + 2
            in_block_comment = False
            continue
        if line[i : i + 2] == "/*":
            in_block_comment = True
            i += 2
            continue
        if line[i : i + 2] == "//":
            break
        out.append(line[i])
        i += 1
    return "".join(out), in_block_comment


def is_umbrella_or_forwarding(path: Path, text: str) -> bool:
    rel = path.relative_to(INCLUDE_ENGINE)
    if len(rel.parts) == 1:
        # include/engine/engine.h or module umbrellas include/engine/<pkg>.h
        return True
    if FORWARDING_MARKER in text:
        return True
    return False


def get_package(root: Path, path: Path) -> Optional[str]:
    try:
        rel = path.relative_to(root)
    except ValueError:
        return None
    if len(rel.parts) < 2:
        return None
    return rel.parts[0]


def check_include_headers() -> List[str]:
    errors: List[str] = []
    if not INCLUDE_ENGINE.exists():
        return ["[MISSING_DIR] include/engine/"]

    for header in sorted(INCLUDE_ENGINE.rglob("*.h")):
        rel = header.relative_to(REPO_ROOT).as_posix()
        text = header.read_text(encoding="utf-8", errors="replace")
        pkg = get_package(INCLUDE_ENGINE, header)
        skip_dag = is_umbrella_or_forwarding(header, text)
        in_block_comment = False

        for line_no, raw_line in enumerate(text.splitlines(), start=1):
            code, in_block_comment = strip_comments(raw_line, in_block_comment)
            if not code.strip():
                continue

            inc_any = RE_INCLUDE_ANY.match(code)
            if inc_any:
                target = inc_any.group(1)
                for pat in VENDOR_INCLUDE_PATTERNS:
                    if pat in target:
                        errors.append(
                            f"[VENDOR_LEAK] {rel}:{line_no} includes '{target}'"
                        )
                        break

            if not skip_dag and pkg in PACKAGE_LAYERS:
                inc_eng = RE_INCLUDE_ENGINE.match(code)
                if inc_eng:
                    target_pkg = inc_eng.group(1)
                    if target_pkg in PACKAGE_LAYERS:
                        src_layer = PACKAGE_LAYERS[pkg]
                        dst_layer = PACKAGE_LAYERS[target_pkg]
                        if dst_layer > src_layer:
                            errors.append(
                                f"[LAYER_VIOLATION] {rel}:{line_no} "
                                f"({pkg} L{src_layer}) includes "
                                f"engine/{target_pkg}/{inc_eng.group(2)} "
                                f"(L{dst_layer})"
                            )

            if RE_USING_NS.search(code):
                errors.append(f"[USING_NAMESPACE] {rel}:{line_no}")

            if RE_CONST_CAST.search(code):
                errors.append(f"[CONST_CAST] {rel}:{line_no}")

    return errors


def check_src_files() -> Tuple[List[str], List[str]]:
    errors: List[str] = []
    warnings: List[str] = []
    if not SRC_ENGINE.exists():
        return ["[MISSING_DIR] src/engine/"], warnings

    for src in sorted(SRC_ENGINE.rglob("*")):
        if src.suffix not in (".cpp", ".h"):
            continue
        rel = src.relative_to(REPO_ROOT).as_posix()
        text = src.read_text(encoding="utf-8", errors="replace")
        lines = text.splitlines()

        if src.suffix == ".cpp" and len(lines) > LOC_WARN_THRESHOLD:
            warnings.append(
                f"[LOC_WARN] {rel} has {len(lines)} lines "
                f"(threshold: {LOC_WARN_THRESHOLD})"
            )

        in_block_comment = False
        # Track previous stripped line to catch split declarations like:
        #   static std::unordered_map<const engine::ecs::Registry*, ...>
        # or wrapped across two lines.
        prev_code = ""
        for line_no, raw_line in enumerate(lines, start=1):
            code, in_block_comment = strip_comments(raw_line, in_block_comment)
            if not code.strip():
                continue

            if RE_CONST_CAST.search(code):
                errors.append(f"[CONST_CAST] {rel}:{line_no}")

            combined = prev_code + " " + code
            if RE_RAW_PTR_STATIC_CACHE.search(code) or (
                not prev_code.rstrip().endswith(";")
                and not RE_RAW_PTR_STATIC_CACHE.search(prev_code)
                and "static " in prev_code
                and RE_RAW_PTR_STATIC_CACHE.search(combined)
            ):
                errors.append(
                    f"[RAW_PTR_STATIC_CACHE] {rel}:{line_no} -> raw Registry* static map"
                )

            prev_code = code

    return errors, warnings


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--baseline",
        action="store_true",
        help="Print all findings and exit 0 (used during incremental refactor slices).",
    )
    args = parser.parse_args()

    errors = check_include_headers()
    src_errors, warnings = check_src_files()
    errors.extend(src_errors)

    for w in warnings:
        print(w)
    for e in errors:
        stream = sys.stdout if args.baseline else sys.stderr
        stream.write(e + "\n")

    if errors and not args.baseline:
        sys.stderr.write(
            f"architecture-check FAILED ({len(errors)} error(s), {len(warnings)} warning(s)).\n"
        )
        return 1

    mode = "BASELINE" if args.baseline else "PASS"
    print(
        f"architecture-check {mode} ({len(errors)} error(s), {len(warnings)} warning(s))."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
