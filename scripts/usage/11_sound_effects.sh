#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
dir="$(mktemp -d)"
trap 'rm -rf "$dir"' EXIT
libs=(-lm)
case "$(uname -s)" in MINGW*|MSYS*) libs=() ;; esac
"${CC:-cc}" -std=c17 -O2 -Wall -Wextra -Werror -D_CRT_SECURE_NO_WARNINGS -I packages/audio/c scripts/fx_test.c ${libs[@]+"${libs[@]}"} -o "$dir/fx_test"
"$dir/fx_test"
