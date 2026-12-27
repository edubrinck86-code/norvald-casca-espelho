#!/bin/bash
# pegar.sh <url> <commit> <pasta>: baixa só aquele commit
set -euo pipefail
git init -q "$3"; git -C "$3" fetch -q --depth 1 "$1" "$2"; git -C "$3" checkout -q FETCH_HEAD
[ "$(git -C "$3" rev-parse HEAD)" = "$2" ] || { echo "commit diferente em $3"; exit 1; }
