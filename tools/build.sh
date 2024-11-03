#!/usr/bin/env bash
set -euo pipefail

me="$(cd "$(dirname "$0")" && pwd)"
repo="$(cd "$me/.." && pwd)"
tree0="${1:-$repo}"
tree="$(cd "$tree0" && pwd)"
name="${2:-build}"
cache="$repo/.cache"
bld="$repo/out/$name"
fqbn="${FQBN:-digistump:avr:digispark-tiny}"

cli="${ARDUINO_CLI:-}"
if [ -z "$cli" ]; then
  if command -v arduino-cli >/dev/null 2>&1; then
    cli="$(command -v arduino-cli)"
  elif [ -x "$cache/arduino-cli-bin/bin/arduino-cli" ]; then
    cli="$cache/arduino-cli-bin/bin/arduino-cli"
  else
    echo "need arduino-cli in PATH or in .cache/arduino-cli-bin/bin" >&2
    exit 1
  fi
fi

base="$(basename "$tree")"
tmp="$(mktemp -d "${TMPDIR:-/tmp}/$base.$name.XXXXXX")"
src="$tmp/$base"
trap 'rm -rf "$tmp"' EXIT

rm -rf "$bld"
mkdir -p "$bld"
cp -a "$tree" "$src"

"$cli" compile --fqbn "$fqbn" --build-path "$bld" "$src"
