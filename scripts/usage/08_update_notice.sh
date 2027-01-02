#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
case "$(uname -s)" in
  MINGW* | MSYS*) echo "skipped linux update notice: Windows does not ship it"; exit 0 ;;
esac
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
mkdir "$dir/bin"
sed "s|^FEED = .*|FEED = \"file://$dir/latest.json\"|" linux/bloodytube-update >"$dir/bin/bloodytube-update"
chmod +x "$dir/bin/bloodytube-update"
echo 1.0.9 >"$dir/version"

both='{"name":"BloodyTube-amd64.deb"},{"name":"BloodyTube-arm64.deb"}'
announce() { printf '{"tag_name":"%s","assets":[%s]}' "$1" "$2" >"$dir/latest.json"; }
expect() {
  local got
  got="$("$dir/bin/bloodytube-update" check 2>"$dir/why" || true)"
  [ "$got" = "$1" ] || { echo "$2: said '$got', not '$1'"; exit 1; }
  [ -n "$got" ] || [ "$(wc -l <"$dir/why")" = 1 ] || { echo "$2: not refused in one line"; exit 1; }
}

expect "" "no feed"
announce v1.0.10 "$both"
expect "manual 1.0.10" "newer version"
announce v1.1 "$both"
expect "manual 1.1" "shorter version"
announce v1.0.9 "$both"
expect none "same version"
announce v1.0.3 "$both"
expect none "older version"
announce v1.0.10 '{"name":"BloodyTube.dmg"}'
expect none "a release without a package"
announce 'v1.0.10 x' "$both"
expect "" "odd version"
echo '[]' >"$dir/latest.json"
expect "" "odd feed"
announce v1.0.10 "$both"
rm "$dir/version"
expect "" "own version unknown"

printf '#!/bin/sh\necho "$1" >"%s/opened"\nexec sleep 8\n' "$dir" >"$dir/bin/xdg-open"
chmod +x "$dir/bin/xdg-open"
start=$SECONDS
[ -z "$(PATH="$dir/bin:$PATH" "$dir/bin/bloodytube-update" page)" ]
[ $((SECONDS - start)) -lt 5 ] || { echo "page: waited for the browser"; exit 1; }
for _ in $(seq 50); do [ -s "$dir/opened" ] && break; sleep 0.1; done
[ "$(cat "$dir/opened")" = https://github.com/harshabuddala/bloodytube/releases/latest ]
echo "checked linux update notice: versions, missing packages, broken feeds and the release page"
