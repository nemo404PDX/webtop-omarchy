#!/bin/bash
# Fetch the exact public upstream tree and apply only the source patch.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
work=${1:?usage: prepare-source.sh DISPOSABLE_WORK_DIRECTORY}
mkdir -p "$work"
work=$(cd "$work" && pwd)
rev=17d85ae9b882af28f238d512124eae129dd1697a
archive="$work/selkies-2.3.0.tar.gz"
if [[ ! -f $archive ]]; then
  curl -fL --retry 2 --max-time 180 "https://codeload.github.com/selkies-project/selkies/tar.gz/$rev" -o "$archive.tmp"
  mv "$archive.tmp" "$archive"
fi
# This revision's observed source archive, followed by the exact host.rs guard.
printf '%s  %s\n' c70a4c29c8b9b3401b9eaed392494985dbd122715b25f3e1c9f2ef4612917df5 "$archive" | sha256sum -c -
if [[ -e $work/src ]]; then
  echo 'Source directory already exists; choose a fresh work directory.' >&2; exit 2
fi
mkdir "$work/src"
tar -xzf "$archive" -C "$work/src" --strip-components=1
python3 "$here/apply.py" "$work/src"
key=$(cd "$work/src" && sh infra/bundle/toolchain.sh key)
[[ $key == 15567cfac6f8b510 ]]
printf 'Pinned, patched source: %s\n' "$work/src"
