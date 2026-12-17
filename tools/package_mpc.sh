#!/bin/sh
# Builds Constellation for standalone MPCs (arm32 + arm64) and packs the folder you copy into "VST2 Plugins".
#   sh tools/package_mpc.sh            -> dist/Constellation-<version>-MPC.zip
# Needs zig (pip install ziglang, or ZIG=/path/to/zig) and python3 with Pillow.
# Same flags as the MPC Plugin Builder SDK: glibc 2.31 targets, Cortex-A17 (32-bit) and Cortex-A55 (64-bit),
# only VSTPluginMain exported.
set -e
cd "$(dirname "$0")/.."
ZIG=${ZIG:-zig}
VERSION=$(python3 -c "import json;print(json.load(open('mpc/plugin.json'))['version'])")
NAME="ECHOSCAPE - VST - Constellation"
OUT="build-mpc/$NAME"
rm -rf build-mpc && mkdir -p "$OUT/VST" "$OUT/Plugin Skins/browser_images"
printf '{ global: VSTPluginMain; local: *; };\n' > build-mpc/exports.map
build() {   # $1 target  $2 cpu  $3 output
  $ZIG c++ -target "$1" -mcpu="$2" -std=c++17 -O2 -fPIC -shared -fvisibility=hidden -fvisibility-inlines-hidden \
    -ffunction-sections -fdata-sections -Impc/src -Idesktop/framework mpc/src/Constellation.cpp -o "$OUT/VST/$3" \
    -Wl,--gc-sections -Wl,-s -Wl,--version-script=build-mpc/exports.map -pthread
}
build arm-linux-gnueabihf.2.31 cortex_a17 constellation-arm32.so
build aarch64-linux-gnu.2.31 cortex_a55 constellation-arm64.so
cp mpc/plugin.json "$OUT/"
cp mpc/skins/* "$OUT/Plugin Skins/"
cp thumbnails/mpc-tile-270x110.png "$OUT/Plugin Skins/browser_images/soundsmode.png"
python3 - "$OUT/Plugin Skins/browser_images/trackedit.png" <<'EOF'
import sys
from PIL import Image
t = Image.open("thumbnails/mpc-tile-270x110.png").convert("RGBA")
t.crop((0, 0, 110, 110)).resize((64, 64), Image.LANCZOS).save(sys.argv[1])
EOF
cp -r mpc/Content "$OUT/"
cp mpc/README-MPC.md "$OUT/README.txt"
cat > "$OUT/version.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<plugincontent version="1.0">
    <version>$VERSION.0</version>
    <uiversion>0.1.0.0</uiversion>
</plugincontent>
EOF
mkdir -p dist
rm -f "dist/Constellation-$VERSION-MPC.zip"
(cd build-mpc && zip -qr "../dist/Constellation-$VERSION-MPC.zip" "$NAME")
echo "dist/Constellation-$VERSION-MPC.zip"
