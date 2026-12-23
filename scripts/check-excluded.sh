#!/usr/bin/env bash
# Fails if any git-tracked file matches the repository's exclusion list.
# Kept in sync with .gitignore; see the "not published" entries there.
set -euo pipefail

violations="$(git ls-files | grep -E \
  '(^|/)(PX5-RTOSX|eclipse-workspace)/|(^|/)sources/tx652/|(^|/)\.cpptest/|(^|/)\.amp/|(^|/)render-[^/]+/|^demos/build/|~\$|(\.o|\.obj|\.elf|\.bin|\.map|\.exe|\.pdb|\.ilk)$' \
  || true)"

if [ -n "$violations" ]; then
  echo "ERROR: excluded files are tracked in git:"
  echo "$violations"
  exit 1
fi
echo "OK: no excluded files are tracked."
