#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
case "$(uname -s)" in
  MINGW* | MSYS*) ;;
  *) echo "skipped windows window: it is a Windows check"; exit 0 ;;
esac
mkdir -p out
dir=$(mktemp -d out/window.XXXXXX)
trap 'rm -rf "$dir"' EXIT
check() {
  clang -std=c17 -Wall -Wextra -Werror -Ipackages/gui/c "scripts/$1.c" -luser32 -lcomctl32 -lruntimeobject -lshcore -lshell32 -lshlwapi -ldwmapi -lgdi32 -lwtsapi32 -lole32 -ladvapi32 -o "$dir/$1"
  timeout 30 "$dir/$1"
}

check bell_windows_test
check glass_windows_test
check now_playing_windows_test
echo "checked windows window: waking once for many rings, and being seen framed, in full screen and minimised, turning pages, the media panel, and the taskbar buttons"
