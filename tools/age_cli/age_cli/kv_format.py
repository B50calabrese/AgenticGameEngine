"""Key-value serializer/deserializer matching engine::serialization::SaveState."""

from pathlib import Path
from typing import Dict, Iterable, List, Optional, Tuple


def sanitize_value(value: str) -> str:
    """Replaces CR/LF characters with spaces, matching SaveState::SetString."""
    return value.replace("\r", " ").replace("\n", " ")


def format_bool(value: bool) -> str:
    return "true" if value else "false"


def format_float(value: float) -> str:
    text = f"{value:.6f}".rstrip("0").rstrip(".")
    return "0" if text in ("", "-0") else text


def parse_kv_string(data: str) -> Dict[str, str]:
    """Parses SaveState key=value text into an ordered dictionary."""
    entries: Dict[str, str] = {}
    for line in data.splitlines():
        if not line:
            continue
        eq_idx = line.find("=")
        if eq_idx < 0:
            continue
        key = line[:eq_idx]
        val = line[eq_idx + 1 :]
        entries[key] = val
    return entries


def parse_kv_file(path: Path) -> Dict[str, str]:
    """Reads and parses a SaveState (.scene / .age) file."""
    return parse_kv_string(path.read_text(encoding="utf-8"))


def serialize_kv(entries: Iterable[Tuple[str, str]]) -> str:
    """Serializes ordered (key, value) pairs into SaveState key=value format."""
    lines: List[str] = []
    for key, value in entries:
        lines.append(f"{key}={sanitize_value(str(value))}")
    return "\n".join(lines) + "\n"


def get_int(entries: Dict[str, str], key: str, default: int = 0) -> int:
    raw = entries.get(key)
    if raw is None:
        return default
    try:
        return int(raw.strip())
    except ValueError:
        return default


def get_uint32(entries: Dict[str, str], key: str, default: int = 0) -> int:
    raw = entries.get(key)
    if raw is None:
        return default
    try:
        parsed = int(raw.strip())
        if parsed < 0:
            return default
        return parsed & 0xFFFFFFFF
    except ValueError:
        return default


def get_float(entries: Dict[str, str], key: str, default: float = 0.0) -> float:
    raw = entries.get(key)
    if raw is None:
        return default
    try:
        return float(raw.strip())
    except ValueError:
        return default


def get_bool(entries: Dict[str, str], key: str, default: bool = False) -> bool:
    raw = entries.get(key)
    if raw is None:
        return default
    val = raw.strip()
    if val in ("true", "1"):
        return True
    if val in ("false", "0"):
        return False
    return default


def get_string(entries: Dict[str, str], key: str, default: str = "") -> str:
    return entries.get(key, default)


def split_int_vector(csv: str) -> List[int]:
    """Matches SceneSerializer SplitIntVector: splits CSV ints, invalid -> -1."""
    if not csv:
        return []
    result: List[int] = []
    for token in csv.split(","):
        if not token:
            continue
        try:
            result.append(int(token))
        except ValueError:
            result.append(-1)
    return result


def parse_solid_tiles(csv: str) -> set:
    """Matches SceneSerializer ParseSolidTiles."""
    return {tile_id for tile_id in split_int_vector(csv) if tile_id >= 0}


def parse_tile_flags(serialized: str) -> Dict[int, int]:
    """Matches SceneSerializer ParseTileFlags (`id:mask,...`)."""
    out: Dict[int, int] = {}
    if not serialized:
        return out
    for entry in serialized.split(","):
        if ":" not in entry:
            continue
        left, right = entry.split(":", 1)
        try:
            tile_id = int(left)
            flags = int(right) & 0xFFFFFFFF
            out[tile_id] = flags
        except ValueError:
            continue
    return out
