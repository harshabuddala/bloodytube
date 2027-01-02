#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
mkdir -p out
dir=$(mktemp -d out/audio.XXXXXX)
trap 'rm -rf "$dir"' EXIT
build() { clang -std=c17 -Wall -Wextra -pthread -Ipackages/audio/c "$@"; }

libm=(-lm)
case "$(uname -s)" in MINGW* | MSYS*) libm=() ;; esac
build scripts/engine_test.c packages/audio/c/chunk_io.c packages/audio/c/air_io.c ${libm[@]+"${libm[@]}"} \
  $(scripts/ffmpeg-flags libavformat libavcodec libavutil libswresample) -o "$dir/engine_test"
build_posix_sinks() {
  if [ "$(uname)" = Darwin ]; then
    build -Iscripts/fakes scripts/sink_linux_test.c -o "$dir/sink_linux_test"
  else
    build scripts/sink_linux_test.c -o "$dir/sink_linux_test"
  fi
  build -Iscripts/fakes scripts/sink_macos_test.c -o "$dir/sink_macos_test"
}

case "$(uname -s)" in
  MINGW* | MSYS*) build scripts/sink_windows_test.c -lole32 -o "$dir/sink_windows_test"; sinks=(sink_windows_test) ;;
  *) build_posix_sinks; sinks=(sink_linux_test sink_macos_test) ;;
esac
for name in engine_test "${sinks[@]}"; do
  timeout 30 "$dir/$name" "$dir" || { echo "$name failed"; exit 1; }
done
echo "checked output recovery, interruptible waits, pause and failure types"
