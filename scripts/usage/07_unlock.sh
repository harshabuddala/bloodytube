#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
case "$(uname -s)" in
  MINGW* | MSYS*) echo "skipped linux unlocker: Windows does not ship it"; exit 0 ;;
esac
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT

refuses() {
  local status=0
  linux/bloodytube-unlock "$@" >"$dir/said" 2>"$dir/why" || status=$?
  [ "$status" = 1 ] && [ ! -s "$dir/said" ] && [ "$(wc -l <"$dir/why")" = 1 ] || { echo "not refused in one line: $*"; exit 1; }
}

echo '_result.sig = s => `s:${s}`; _result.n = n => `n:${n}`' >"$dir/good.js"
echo '_result.sig = s => s; _result.n = n => undefined' >"$dir/half.js"
echo 'x{{{' >"$dir/broken.js"
printf '\xff\xfe' >"$dir/binary.js"
: >"$dir/empty.js"

[ "$(linux/bloodytube-unlock unlock "$dir/good.js" abc xyz)" = $'s:abc\nn:xyz' ]
for name in half broken binary empty missing; do refuses unlock "$dir/$name.js" abc xyz; done
refuses prepare "$dir/broken.js" "$dir/out.js"
[ ! -e "$dir/out.js" ]
echo "checked linux unlocker: a solved pair, and broken scripts refused in one line"
