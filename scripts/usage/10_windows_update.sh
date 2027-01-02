#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
case "$(uname -s)" in
  MINGW* | MSYS*) ;;
  *) echo "skipped windows update: it is a Windows check"; exit 0 ;;
esac
mkdir -p out
dir=$(mktemp -d out/update.XXXXXX)
mkdir "$dir/site" "$dir/home"
server=""
trap '[ -z "$server" ] || kill "$server" 2>/dev/null || true; rm -rf "$dir"' EXIT
port=8765
base="http://127.0.0.1:$port"

MSYS2_ARG_CONV_EXCL='*' clang -std=c17 -Wall -Wextra -Werror "-DBYM_VERSION=\"1.0.9\"" \
  "-DBYM_FEED=\"$base/latest.json\"" "-DBYM_FILES=\"$base/files/\"" windows/update.c \
  -lwinhttp -lbcrypt -lshell32 -ladvapi32 -o "$dir/update.exe"

python -m http.server "$port" --bind 127.0.0.1 --directory "$dir/site" >/dev/null 2>&1 &
server=$!
mkdir "$dir/site/files"
printf 'new setup' >"$dir/site/files/BloodyTube-Setup.exe"
good="sha256:$(sha256sum "$dir/site/files/BloodyTube-Setup.exe" | cut -d' ' -f1)"
export LOCALAPPDATA
LOCALAPPDATA="$(cygpath -w "$PWD/$dir/home")"
kept="$dir/home/bloodytube/update/BloodyTube-Setup.exe"

announce() {
  printf '{"tag_name":"%s","name":"x","assets":[{"name":"%s","uploader":{"login":"x"},"digest":"%s","browser_download_url":"%s"}]}' \
    "$1" "$2" "$3" "$4" >"$dir/site/latest.json"
}
setup() { announce "$1" BloodyTube-Setup.exe "${2:-$good}" "${3:-$base/files/BloodyTube-Setup.exe}"; }
expect() {
  local got
  got="$(timeout 60 "$dir/update.exe" "$1" | tail -n 1 || true)"
  [ "$got" = "$2" ] || { echo "windows update, $3: said '$got', not '$2'"; exit 1; }
}

for _ in $(seq 50); do curl -fs "$base/files/" >/dev/null && break; sleep 0.2; done
expect check "" "no feed"
setup v1.0.10
expect check "offer 1.0.10" "newer version"
setup v1.1
expect check "offer 1.1" "shorter version"
setup v1.0.9
expect check none "same version"
setup v1.0.3
expect check none "older version"
setup 'v1.0.10x'
expect check "" "odd version"
announce v1.0.10 BloodyTube.dmg "$good" "$base/files/BloodyTube.dmg"
expect check "manual 1.0.10" "a release without an installer"
setup v1.0.10 "$good" "http://127.0.0.1:$port/elsewhere/BloodyTube-Setup.exe"
expect check "manual 1.0.10" "a file from elsewhere"
setup v1.0.10 "sha256:$(printf '0%.0s' $(seq 64))"
expect fetch "100" "wrong checksum"
[ ! -e "$kept" ] || { echo "windows update: kept a file with the wrong checksum"; exit 1; }
expect install "" "nothing fetched"
setup v1.0.10
expect fetch "ready 1.0.10" "download"
cmp -s "$kept" "$dir/site/files/BloodyTube-Setup.exe" || { echo "windows update: the download differs"; exit 1; }
expect check "ready 1.0.10" "already downloaded"
echo changed >>"$kept"
expect install "" "a changed download"
echo "checked windows update: versions, source, checksum, download and tampering"
