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
    pkgname=${name%-*-*}
    pkgversion=${name#"$pkgname"-}
    if [[ $(pacman -Q "$pkgname" 2>/dev/null || true) == "$pkgname $pkgversion" ]]; then
        continue
    fi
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
plain-0.4.2-1 91aa803b84f3e631fc122726f437a92312f2c8f3eaa8bec25f136cacda5d3fc9
omawrite-0.7.9-1 b94a71afb576e9e92dd0b0e81ad00d0888f675f61224dbf5ddb5f844aa6dedbc
omacalc-0.4.2-1 ebb866f31f1573a6a8d1170d9dd45b200b796142e16f2bca1cc934c7e7217e37
dotnet-runtime-bin-10.0.405-1 5fe3e11292c5285156500a17d1b560aa189e7b31c5a01f301cb7c210e6f00c98
dotnet-host-bin-10.0.405-1 c785cb13b5f42703f1c6cf317b8b0d6834a6efca387ad3bd7fdd9297f61c9445
pinta-3.1.2-1 ebdf1b4de706b67e955027fe5817baf0d5848cf65066ed6102dccbbd2b25892d
omasnap-1.27.0-1 224a4edd48df9101d9331b2ef33aeca7407ee1dd51a673bb306dac95b9d4411d
omarchy-nvim-2026.9.21-8 34779451c14509bba3c10ebc887f44c01888f44156992531d2b3d0083ba51317
PACKAGES
# Local package signatures are checked by pacman as well.
if (( ${#packages[@]} )); then pacman -U --noconfirm "${packages[@]}"; fi
pacman -Scc --noconfirm
