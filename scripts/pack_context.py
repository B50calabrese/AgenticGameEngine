#!/usr/bin/env python3
"""Task-scoped context packer for AgenticGameEngine agents (stdlib-only)."""

import argparse
import json
from pathlib import Path
import re
import sys
from typing import Dict, List, Optional

REPO_ROOT = Path(__file__).resolve().parents[1]
MANIFEST_PATH = REPO_ROOT / "api_manifest.json"
DIGEST_PATH = REPO_ROOT / "AGENT_API.md"
CONSUMER_PATH = REPO_ROOT / "CONSUMER_AGENTS.md"

SUBSYSTEM_DOC_MAP: Dict[str, List[str]] = {
    "core": ["docs/subsystems/core.md"],
    "math": ["docs/subsystems/core.md"],
    "platform": ["docs/subsystems/platform.md"],
    "input": ["docs/subsystems/input.md"],
    "audio": ["docs/subsystems/audio_serialization.md"],
    "assets": ["docs/subsystems/core.md"],
    "ui": ["docs/subsystems/ui.md"],
    "serialization": ["docs/subsystems/audio_serialization.md"],
    "renderer": ["docs/subsystems/renderer.md"],
    "render25d": ["docs/subsystems/renderer.md", "docs/guides/frame_loop_and_render_passes.md"],
    "ecs": ["docs/subsystems/ecs.md"],
    "physics": ["docs/subsystems/physics.md"],
    "scripting": ["docs/subsystems/scripting.md"],
    "debug": ["docs/subsystems/debug.md"],
    "app": ["docs/subsystems/core.md", "docs/guides/frame_loop_and_render_passes.md"],
}


def extract_digest_section(digest_text: str, subsystem: str) -> str:
    pattern = re.compile(rf"^## {re.escape(subsystem)}\b.*$", re.MULTILINE)
    match = pattern.search(digest_text)
    if not match:
        return ""
    start = match.start()
    next_heading = re.search(r"^## ", digest_text[match.end() :], re.MULTILINE)
    end = match.end() + next_heading.start() if next_heading else len(digest_text)
    return digest_text[start:end].strip()


def truncate_bytes(text: str, max_bytes: Optional[int]) -> str:
    if max_bytes is None or max_bytes <= 0:
        return text
    encoded = text.encode("utf-8")
    if len(encoded) <= max_bytes:
        return text
    footer = f"\n\n[truncated to {max_bytes} bytes]\n"
    footer_bytes = footer.encode("utf-8")
    budget = max(0, max_bytes - len(footer_bytes))
    clipped = encoded[:budget].decode("utf-8", errors="ignore")
    return clipped + footer


def pack_scope(scope: str, max_bytes: Optional[int] = None) -> str:
    if not MANIFEST_PATH.exists() or not DIGEST_PATH.exists():
        raise FileNotFoundError(
            "AGENT_API.md or api_manifest.json missing. Run: python3 scripts/gen_api_digest.py"
        )
    digest_text = DIGEST_PATH.read_text(encoding="utf-8")
    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    subsystems = manifest.get("subsystems", {})

    chunks: List[str] = []
    if scope == "consumer":
        if CONSUMER_PATH.exists():
            chunks.append(CONSUMER_PATH.read_text(encoding="utf-8").strip())
        chunks.append(digest_text.strip())
    elif scope in subsystems:
        meta = subsystems[scope]
        chunks.append(
            f"# Context Pack: `{scope}` (L{meta['layer']}, `{meta['umbrella']}`)\n\n"
            f"- **Namespace**: `{meta['namespace']}`\n"
            f"- **Canonical Headers ({len(meta['headers'])})**: "
            + ", ".join(f"`{h}`" for h in meta["headers"])
        )
        section = extract_digest_section(digest_text, scope)
        if section:
            chunks.append(section)
        for doc_rel in SUBSYSTEM_DOC_MAP.get(scope, []):
            doc_path = REPO_ROOT / doc_rel
            if doc_path.exists():
                chunks.append(f"---\n<!-- Source: {doc_rel} -->\n\n{doc_path.read_text(encoding='utf-8').strip()}")
    else:
        valid = ["consumer"] + sorted(subsystems.keys())
        raise ValueError(f"Unknown scope '{scope}'. Valid scopes: {', '.join(valid)}")

    combined = "\n\n".join(chunks).rstrip() + "\n"
    return truncate_bytes(combined, max_bytes)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--scope",
        default="consumer",
        help="Context scope: consumer, renderer, ecs, physics, scripting, ui, audio, serialization, render25d, etc.",
    )
    parser.add_argument(
        "--max-bytes",
        type=int,
        default=None,
        help="Maximum output size in UTF-8 bytes.",
    )
    parser.add_argument(
        "--out",
        type=Path,
        default=None,
        help="Write context pack to file instead of stdout.",
    )
    args = parser.parse_args()

    try:
        output = pack_scope(args.scope, max_bytes=args.max_bytes)
    except Exception as exc:
        sys.stderr.write(f"pack-context error: {exc}\n")
        return 1

    if args.out is not None:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        args.out.write_text(output, encoding="utf-8")
    else:
        sys.stdout.write(output)
    return 0


if __name__ == "__main__":
    sys.exit(main())
