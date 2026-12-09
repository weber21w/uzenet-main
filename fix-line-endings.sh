#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

PATTERNS=(
	"Makefile"
	"*.mk"
	"*.sh"
	"*.c"
	"*.h"
	"*.md"
	"*.txt"
	"*.conf"
	"*.service"
	"*.json"
	"*.html"
	"*.css"
	"*.js"
	"*.py"
	"*.yml"
	"*.yaml"
)

FILES=()
for pat in "${PATTERNS[@]}"; do
	while IFS= read -r -d '' f; do
		FILES+=("$f")
	done < <(find . -path "./.git" -prune -o -type f -name "$pat" -print0)
done

CHANGED=0
for f in "${FILES[@]}"; do
	if ! grep -q $'\r' "$f"; then
		continue
	fi
	perl -pi -e 's/\r\n/\n/g; s/\r/\n/g' "$f"
	CHANGED=$((CHANGED+1))
done

echo "Converted CRLF->LF in $CHANGED file(s)."
