#!/usr/bin/env python3
"""Generate compact AGENT_API.md and machine-readable api_manifest.json from include/engine/."""

import argparse
import json
from pathlib import Path
import re
import sys
from typing import Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parents[1]
INCLUDE_ENGINE = REPO_ROOT / "include" / "engine"
OUT_DIGEST = REPO_ROOT / "AGENT_API.md"
OUT_MANIFEST = REPO_ROOT / "api_manifest.json"
VERSION_FILE = REPO_ROOT / "src" / "engine" / "core" / "version.cpp"

FORWARDING_MARKER = "@deprecated-forwarding-header"

SUBSYSTEM_META: Dict[str, Tuple[int, str, str]] = {
    "core": (0, "engine::core", "engine/core.h"),
    "math": (0, "engine::math", "engine/math.h"),
    "platform": (0, "engine::platform", "engine/platform.h"),
    "input": (1, "engine::input", "engine/input.h"),
    "audio": (1, "engine::audio", "engine/audio.h"),
    "assets": (1, "engine::assets", "engine/assets.h"),
    "ui": (1, "engine::ui", "engine/ui.h"),
    "serialization": (1, "engine::serialization", "engine/serialization.h"),
    "renderer": (1, "engine::renderer", "engine/renderer.h"),
    "render25d": (1, "engine::renderer::render25d", "engine/render25d.h"),
    "ecs": (2, "engine::ecs", "engine/ecs.h"),
    "physics": (2, "engine::physics", "engine/physics.h"),
    "scripting": (2, "engine::scripting", "engine/scripting.h"),
    "debug": (2, "engine::debug", "engine/debug.h"),
    "app": (3, "engine::app", "engine/app.h"),
}

SUBSYSTEM_ORDER = list(SUBSYSTEM_META.keys())

RE_NS = re.compile(r"\bnamespace\s+(engine(?:::[A-Za-z0-9_]+)*)\s*\{")
RE_TYPE = re.compile(
    r"^\s*(?:template\s*<[^>]*>\s*)?"
    r"(?:(class|struct)\s+(?:final\s+)?([A-Za-z_][A-Za-z0-9_]*)\s*(?::[^;{]+)?(?:\{|;)"
    r"|enum\s+class\s+([A-Za-z_][A-Za-z0-9_]*)\s*(?::[^{;]+)?\{)"
)
RE_ALIAS = re.compile(r"^\s*using\s+([A-Za-z_][A-Za-z0-9_]*)\s*=")
RE_FREE_FN = re.compile(
    r"^\s*(?:inline\s+|static\s+|constexpr\s+|explicit\s+)*"
    r"(?:[A-Za-z_][A-Za-z0-9_:<>*,&\s]*?)\b([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*\)\s*(?:const)?\s*(?:;|=|\{)"
)
RE_METHOD = re.compile(
    r"^\s*(?:virtual\s+|static\s+|inline\s+|constexpr\s+|explicit\s+)*"
    r"(?:[A-Za-z_][A-Za-z0-9_:<>*,&\s]*?)\b([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{}]*\)\s*"
    r"(?:const)?\s*(?:noexcept)?\s*(?:override)?\s*(?:=\s*0)?\s*(?:;|=|\{)"
)
SKIP_NAMES = {
    "if",
    "for",
    "while",
    "switch",
    "return",
    "sizeof",
    "decltype",
    "alignas",
    "static_assert",
    "delete",
    "default",
    "operator",
    "main",
}


def read_engine_version() -> str:
    if not VERSION_FILE.exists():
        return "0.2.0"
    text = VERSION_FILE.read_text(encoding="utf-8", errors="replace")
    match = re.search(r'"(\d+\.\d+\.\d+)"', text)
    if match:
        return match.group(1)
    major = re.search(r"kVersionMajor\s*=\s*(\d+)", text)
    minor = re.search(r"kVersionMinor\s*=\s*(\d+)", text)
    patch = re.search(r"kVersionPatch\s*=\s*(\d+)", text)
    if major and minor and patch:
        return f"{major.group(1)}.{minor.group(1)}.{patch.group(1)}"
    return "0.2.0"


def strip_comments_and_deprecated(text: str) -> str:
    """Remove C/C++ comments and collapse preprocessor lines."""
    out: List[str] = []
    i = 0
    n = len(text)
    in_block = False
    in_line = False
    while i < n:
        ch = text[i]
        nxt = text[i : i + 2]
        if in_block:
            if nxt == "*/":
                in_block = False
                i += 2
            else:
                if ch == "\n":
                    out.append("\n")
                i += 1
            continue
        if in_line:
            if ch == "\n":
                in_line = False
                out.append("\n")
            i += 1
            continue
        if nxt == "/*":
            in_block = True
            i += 2
            continue
        if nxt == "//":
            in_line = True
            i += 2
            continue
        out.append(ch)
        i += 1
    return "".join(out)


def classify_subsystem(rel_parts: Tuple[str, ...]) -> Optional[str]:
    if len(rel_parts) < 2:
        return None
    pkg = rel_parts[0]
    if pkg == "renderer" and len(rel_parts) >= 3 and rel_parts[1] == "render25d":
        return "render25d"
    if pkg in SUBSYSTEM_META:
        return pkg
    return None


def parse_header(header: Path) -> Dict[str, object]:
    raw = header.read_text(encoding="utf-8", errors="replace")
    cleaned = strip_comments_and_deprecated(raw)

    ns_matches = list(RE_NS.finditer(cleaned))
    namespace = ns_matches[-1].group(1) if ns_matches else "engine"

    types: List[str] = []
    methods: Dict[str, List[str]] = {}
    free_fns: List[str] = []

    depth = 0
    ns_depth = 0
    current_class: Optional[str] = None
    class_depth: int = -1
    access = "public"
    skip_deprecated = False
    pending_template = False

    lines = cleaned.splitlines()
    for line in lines:
        stripped = line.strip()
        if not stripped or stripped.startswith("#"):
            continue
        if "[[deprecated" in stripped:
            if ";" not in stripped and "{" not in stripped:
                skip_deprecated = True
            continue
        if skip_deprecated:
            if ";" in stripped or "}" in stripped:
                skip_deprecated = False
            continue

        # Track namespace opening quickly
        if depth == 0 and RE_NS.match(stripped):
            depth += stripped.count("{") - stripped.count("}")
            ns_depth = depth
            continue

        # Track template header on previous line
        if stripped.startswith("template") and stripped.endswith(">"):
            pending_template = True
            continue

        if current_class is not None and depth == class_depth:
            if stripped.startswith("public:"):
                access = "public"
                continue
            if stripped.startswith("private:") or stripped.startswith("protected:"):
                access = "private"
                continue

        # Detect class/struct/enum class declarations at namespace scope
        if depth == ns_depth:
            m_type = RE_TYPE.match(stripped)
            if m_type and not stripped.startswith("friend "):
                kind = m_type.group(1) or "enum"
                name = m_type.group(2) or m_type.group(3)
                is_fwd = stripped.endswith(";") and "{" not in stripped
                if name and not is_fwd:
                    if name not in types:
                        types.append(name)
                    if kind in ("class", "struct") and "{" in stripped:
                        current_class = name
                        class_depth = depth + 1
                        access = "private" if kind == "class" else "public"
                        methods.setdefault(name, [])
                pending_template = False
                depth += stripped.count("{") - stripped.count("}")
                if current_class is not None and depth < class_depth:
                    current_class = None
                    class_depth = -1
                continue

            m_alias = RE_ALIAS.match(stripped)
            if m_alias and "[[deprecated" not in stripped:
                aname = m_alias.group(1)
                if aname not in ("namespace",):
                    if aname not in types:
                        types.append(aname)
                pending_template = False
                depth += stripped.count("{") - stripped.count("}")
                continue

            if not pending_template:
                m_fn = RE_FREE_FN.match(stripped)
                if m_fn and "operator" not in stripped and "=" not in stripped.split("(")[0]:
                    fname = m_fn.group(1)
                    if fname not in SKIP_NAMES and fname not in types and fname not in free_fns:
                        free_fns.append(fname)
            pending_template = False

        elif current_class is not None and depth == class_depth and access == "public":
            if (
                not stripped.startswith("~")
                and not stripped.startswith(current_class + "(")
                and not stripped.startswith("friend ")
                and not stripped.startswith("using ")
                and "operator" not in stripped
            ):
                m_method = RE_METHOD.match(stripped)
                if m_method:
                    mname = m_method.group(1)
                    if (
                        mname not in SKIP_NAMES
                        and mname != current_class
                        and mname not in methods[current_class]
                    ):
                        methods[current_class].append(mname)
            pending_template = False

        delta = stripped.count("{") - stripped.count("}")
        depth = max(0, depth + delta)
        if current_class is not None and depth < class_depth:
            current_class = None
            class_depth = -1

    # Deduplicate keeping order
    return {
        "namespace": namespace,
        "types": types,
        "methods": methods,
        "free_fns": free_fns,
    }


def collect_headers() -> Tuple[List[str], Dict[str, List[Tuple[str, Dict[str, object]]]]]:
    umbrellas: List[str] = []
    by_subsystem: Dict[str, List[Tuple[str, Dict[str, object]]]] = {
        k: [] for k in SUBSYSTEM_ORDER
    }

    for header in sorted(INCLUDE_ENGINE.rglob("*.h")):
        raw = header.read_text(encoding="utf-8", errors="replace")
        if FORWARDING_MARKER in raw:
            continue
        rel = header.relative_to(INCLUDE_ENGINE)
        rel_repo = f"include/engine/{rel.as_posix()}"
        if len(rel.parts) == 1:
            umbrellas.append(rel_repo)
            continue
        sub = classify_subsystem(rel.parts)
        if sub is None:
            continue
        parsed = parse_header(header)
        by_subsystem[sub].append((rel_repo, parsed))

    return umbrellas, by_subsystem


def format_digest_and_manifest(
    version: str,
    umbrellas: List[str],
    by_subsystem: Dict[str, List[Tuple[str, Dict[str, object]]]],
) -> Tuple[str, str]:
    umbrella_names = ", ".join(f"`{u.replace('include/', '')}`" for u in umbrellas)

    md_lines: List[str] = [
        "<!-- Auto-generated by scripts/gen_api_digest.py — do not edit manually -->",
        f"# AgenticGameEngine API Digest (`v{version}`)",
        "",
        "Compact canonical surface (deprecated forwarding shims omitted). Rules: [`CONSUMER_AGENTS.md`](CONSUMER_AGENTS.md) | Manifest: [`api_manifest.json`](api_manifest.json).",
        f"**Umbrellas**: {umbrella_names}",
        "",
    ]

    manifest_subsystems: Dict[str, Dict[str, object]] = {}

    for sub in SUBSYSTEM_ORDER:
        entries = by_subsystem.get(sub, [])
        if not entries:
            continue
        layer, default_ns, umbrella = SUBSYSTEM_META[sub]
        md_lines.append(f"## {sub} (L{layer}, `{umbrella}`)")

        sub_headers: List[str] = []
        sub_types: List[str] = []

        for rel_repo, parsed in entries:
            inc = rel_repo.replace("include/", "")
            ns = str(parsed["namespace"])
            types = list(parsed["types"])  # type: ignore[arg-type]
            methods = dict(parsed["methods"])  # type: ignore[arg-type]
            free_fns = list(parsed["free_fns"])  # type: ignore[arg-type]

            sub_headers.append(rel_repo)
            for t in types:
                if t not in sub_types:
                    sub_types.append(t)

            # Build compact single-line summary per header
            parts: List[str] = []
            for t in types:
                mlist = methods.get(t, [])
                if mlist:
                    shown = mlist[:12]
                    suffix = f",+{len(mlist) - len(shown)}" if len(mlist) > len(shown) else ""
                    parts.append(f"{t}({', '.join(shown)}{suffix})")
                else:
                    parts.append(t)
            for fn in free_fns[:8]:
                if fn not in types:
                    parts.append(f"{fn}()")
            if len(free_fns) > 8:
                parts.append(f"+{len(free_fns) - 8}fn")

            ns_tag = f" [{ns}]" if ns != default_ns else ""
            summary = "; ".join(parts) if parts else "(constants/macros)"
            md_lines.append(f"- `{inc}`{ns_tag}: {summary}")

        md_lines.append("")
        manifest_subsystems[sub] = {
            "layer": layer,
            "namespace": default_ns,
            "umbrella": umbrella,
            "headers": sorted(sub_headers),
            "types": sorted(sub_types),
        }

    digest_text = "\n".join(md_lines).rstrip() + "\n"
    manifest_obj = {
        "engine_version": version,
        "umbrellas": sorted(umbrellas),
        "subsystems": manifest_subsystems,
    }
    manifest_text = json.dumps(manifest_obj, indent=2) + "\n"
    return digest_text, manifest_text


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check",
        action="store_true",
        help="Verify AGENT_API.md and api_manifest.json are up to date without writing.",
    )
    args = parser.parse_args()

    version = read_engine_version()
    umbrellas, by_subsystem = collect_headers()
    digest_text, manifest_text = format_digest_and_manifest(version, umbrellas, by_subsystem)

    if args.check:
        errors: List[str] = []
        if not OUT_DIGEST.exists() or OUT_DIGEST.read_text(encoding="utf-8") != digest_text:
            errors.append("[STALE_DIGEST] AGENT_API.md is missing or out of date.")
        if not OUT_MANIFEST.exists() or OUT_MANIFEST.read_text(encoding="utf-8") != manifest_text:
            errors.append("[STALE_MANIFEST] api_manifest.json is missing or out of date.")
        if errors:
            for e in errors:
                sys.stderr.write(e + "\n")
            sys.stderr.write("Run: python3 scripts/gen_api_digest.py\n")
            return 1
        print(
            f"api-digest PASS (AGENT_API.md={len(digest_text.encode('utf-8'))}B, "
            f"api_manifest.json={len(manifest_text.encode('utf-8'))}B)."
        )
        return 0

    OUT_DIGEST.write_text(digest_text, encoding="utf-8")
    OUT_MANIFEST.write_text(manifest_text, encoding="utf-8")
    print(
        f"Generated AGENT_API.md ({len(digest_text.encode('utf-8'))} bytes) and "
        f"api_manifest.json ({len(manifest_text.encode('utf-8'))} bytes)."
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
