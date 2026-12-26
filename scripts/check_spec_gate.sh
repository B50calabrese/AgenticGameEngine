#!/usr/bin/env bash
# scripts/check_spec_gate.sh
# Verifies that feature specs in docs/specs/<feature>.md have `status: APPROVED`
# and that no modified files outside `docs/specs/` violate `allowed_paths`.

set -euo pipefail

BASE_REF="${BASE_REF:-origin/main}"
if ! git rev-parse --verify "${BASE_REF}" >/dev/null 2>&1; then
  if git rev-parse --verify main >/dev/null 2>&1; then
    BASE_REF="main"
  else
    echo "[spec-gate] ERROR: Neither origin/main nor main ref found." >&2
    exit 1
  fi
fi

declare -a SPEC_FILES=()

if [[ $# -ge 1 ]]; then
  for arg in "$@"; do
    if [[ ! -f "$arg" ]]; then
      echo "[spec-gate] ERROR: Spec file not found: $arg" >&2
      exit 1
    fi
    SPEC_FILES+=("$arg")
  done
else
  while IFS= read -r candidate; do
    [[ -z "$candidate" ]] && continue
    case "$candidate" in
      docs/specs/README.md|docs/specs/TEMPLATE.md|docs/specs/archive/*)
        continue
        ;;
      docs/specs/*.md)
        if [[ -f "$candidate" ]]; then
          SPEC_FILES+=("$candidate")
        fi
        ;;
    esac
  done < <(git diff --name-only "${BASE_REF}...HEAD" -- 'docs/specs/*.md')
fi

if [[ ${#SPEC_FILES[@]} -eq 0 ]]; then
  echo "[spec-gate] No active feature spec (docs/specs/<feature>.md) detected in diff against ${BASE_REF}; skipping gate."
  exit 0
fi

extract_frontmatter() {
  local file="$1"
  awk '
    NR == 1 {
      if ($0 !~ /^---[[:space:]]*$/) { exit 1 }
      in_fm = 1
      next
    }
    in_fm && /^---[[:space:]]*$/ { found_end = 1; exit 0 }
    in_fm { print }
    END { if (!in_fm || !found_end) exit 1 }
  ' "$file"
}

declare -a ALLOWED_PATHS=()

for spec in "${SPEC_FILES[@]}"; do
  echo "[spec-gate] Checking spec: ${spec}"
  if ! frontmatter="$(extract_frontmatter "$spec")"; then
    echo "[spec-gate] FAIL: Missing or malformed YAML frontmatter in ${spec}" >&2
    exit 1
  fi

  status_val="$(printf '%s\n' "$frontmatter" | awk '
    /^[[:space:]]*status:[[:space:]]*/ {
      line = $0
      sub(/^[[:space:]]*status:[[:space:]]*/, "", line)
      sub(/[[:space:]]*#.*$/, "", line)
      gsub(/^[[:space:]"'\'']+|[[:space:]"'\'']+$/, "", line)
      print line
      exit
    }
  ')"

  if [[ "$status_val" != "APPROVED" ]]; then
    echo "[spec-gate] FAIL: ${spec} has status '${status_val:-<unset>}' (expected 'APPROVED')." >&2
    exit 1
  fi

  spec_paths_count=0
  while IFS= read -r entry; do
    [[ -z "$entry" ]] && continue
    ALLOWED_PATHS+=("$entry")
    spec_paths_count=$((spec_paths_count + 1))
  done < <(printf '%s\n' "$frontmatter" | awk '
    /^[[:space:]]*allowed_paths:[[:space:]]*(#.*)?$/ { in_list = 1; next }
    in_list && /^[^[:space:]-]/ { in_list = 0 }
    in_list && /^[[:space:]]*-[[:space:]]*/ {
      item = $0
      sub(/^[[:space:]]*-[[:space:]]*/, "", item)
      sub(/[[:space:]]*#.*$/, "", item)
      gsub(/^[[:space:]"'\'']+|[[:space:]"'\'']+$/, "", item)
      if (length(item) > 0) print item
    }
  ')

  if [[ $spec_paths_count -eq 0 ]]; then
    echo "[spec-gate] FAIL: ${spec} defines no entries under allowed_paths." >&2
    exit 1
  fi
done

matches_allowed_path() {
  local changed="$1"
  local pattern
  for pattern in "${ALLOWED_PATHS[@]}"; do
    if [[ "$pattern" == */ ]]; then
      if [[ "$changed" == "${pattern}"* ]]; then
        return 0
      fi
    elif [[ "$pattern" == *"*"* || "$pattern" == *"?"* ]]; then
      # shellcheck disable=SC2053
      if [[ "$changed" == $pattern ]]; then
        return 0
      fi
    else
      if [[ "$changed" == "$pattern" ]]; then
        return 0
      fi
    fi
  done
  return 1
}

declare -a VIOLATIONS=()
while IFS= read -r changed_file; do
  [[ -z "$changed_file" ]] && continue
  if [[ "$changed_file" == docs/specs/* ]]; then
    continue
  fi
  if ! matches_allowed_path "$changed_file"; then
    VIOLATIONS+=("$changed_file")
  fi
done < <(git diff --name-only "${BASE_REF}...HEAD")

if [[ ${#VIOLATIONS[@]} -gt 0 ]]; then
  echo "[spec-gate] FAIL: Modified files outside allowed_paths (${BASE_REF}...HEAD):" >&2
  for v in "${VIOLATIONS[@]}"; do
    echo "  - ${v}" >&2
  done
  exit 1
fi

echo "[spec-gate] PASS: Spec status is APPROVED and all modified files respect allowed_paths."
