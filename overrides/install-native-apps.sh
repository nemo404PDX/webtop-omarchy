#!/bin/bash
set -euo pipefail
# Pinned official ARM64 packages, with the publisher's WKD key and hashes.
test "$(uname -m)" = aarch64
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
export GNUPGHOME="$work/gnupg"
mkdir -m700 "$GNUPGHOME"
key=40DFB630FF42BCFFB047046CF0134EE680CAC571
gpg --batch --quiet --auto-key-locate clear,nodefault,wkd --locate-external-keys pkgs@omarchy.org
gpg --batch --export "$key" > "$work/omarchy.gpg"
test -s "$work/omarchy.gpg"
pacman-key --add "$work/omarchy.gpg"
pacman-key --lsign-key "$key"
cd "$work"
packages=()
while read -r name hash; do
    file="$name-aarch64.pkg.tar.zst"
    curl -fsSL --retry 3 "https://pkgs.omarchy.org/stable/aarch64/$file" -o "$file"
    curl -fsSL --retry 3 "https://pkgs.omarchy.org/stable/aarch64/$file.sig" -o "$file.sig"
    printf '%s  %s\n' "$hash" "$file" | sha256sum -c -
    gpg --batch --verify "$file.sig" "$file"
    packages+=("$file")
done <<'PACKAGES'
folio-0.8.7-1 01f769364f912d7f688ed490af4897df3c869ab7d143cc37635d29c361169fb8
omaview-0.1.2-1 a9926349a28589bdd73d7947b0a09db1a7203379ac90294421a6da5f6b09e213
qtengine-0.2.4-10 db206fc53dbe8c98f1355cf001b8569af7b61893bce25b8c1c7142ac231eb6fd
PACKAGES
# Local package signatures are checked by pacman as well.
pacman -U --noconfirm "${packages[@]}"
pacman -Scc --noconfirm
