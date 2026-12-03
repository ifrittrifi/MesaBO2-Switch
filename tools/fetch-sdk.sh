#!/bin/sh
# Menyusun SDK Mesa Horizon (NVK statis untuk Switch) dari salinan di repo ini (sdk/*.part*, rilis BO2 1.1.0),
# memeriksa SHA-256, lalu mengekstrak. Bila bagian tidak ada, jatuh kembali ke unduhan dari rilis BO2.
# Pakai: tools/fetch-sdk.sh [folder_tujuan]   (bawaan: ./sdk)
# Hasil: <folder_tujuan>/portlibs adalah nilai MESA_SDK. Baris terakhir keluaran menampilkan jalurnya.
set -eu
DEST=${1:-sdk}
TAG=Release-1.1.0
ASSET='bo2-360-nx-release-1.1.0-switch%2Bwindows-build-kit.zip'
SHA256=5c973a38b0921650ebfddf47fd9064f46f5aefa60d019a84371cfb0af328a26f
URL="https://github.com/AlvaroEPena/bo2-360-nx/releases/download/$TAG/$ASSET"
mkdir -p "$DEST"
ZIP="$DEST/kit.zip"
HERE=$(cd "$(dirname "$0")/.." && pwd)
if [ ! -s "$ZIP" ]; then
    if ls "$HERE"/sdk/bo2-kit-1.1.0.zip.part* >/dev/null 2>&1; then cat "$HERE"/sdk/bo2-kit-1.1.0.zip.part* > "$ZIP"
    else curl --fail --location --retry 3 "$URL" --output "$ZIP"; fi
fi
echo "$SHA256  $ZIP" | sha256sum -c -
rm -rf "$DEST/kit" && mkdir -p "$DEST/kit"
unzip -q "$ZIP" -d "$DEST/kit"
MANIFEST=$(find "$DEST/kit" -type f -path '*/runtime/manifest.json' -print -quit)
[ -n "$MANIFEST" ] || { echo "manifest.json tidak ditemukan" >&2; exit 1; }
SDK=$(cd "$(dirname "$MANIFEST")/switch/portlibs" && pwd)
for f in lib/libvulkan.a lib/libzstd.a include/vulkan/vulkan.h; do
    [ -s "$SDK/$f" ] || { echo "berkas SDK tidak ada: $f" >&2; exit 1; }
done
LIC=$(dirname "$MANIFEST")/licenses
[ -d "$LIC" ] && cp -r "$LIC" "$DEST/licenses"
echo "MESA_SDK=$SDK"
