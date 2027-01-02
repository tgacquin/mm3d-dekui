#!/usr/bin/env bash
set -euo pipefail
python3 -m unittest discover -s tools/mm3d -p 'test_*.py'
cmake -S . -B build-deck -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_LINKER=/etc/bin/ld.lld \
  -DENABLE_MM3D_PRESENTATION=ON -DENABLE_MM3D_GAME_FOLDER=ON \
  -DENABLE_QT=ON -DENABLE_VULKAN=ON \
  -DENABLE_LIBRETRO=OFF -DENABLE_ROOM_STANDALONE=OFF \
  -DENABLE_DISCORD_RPC=OFF -DENABLE_QT_UPDATE_CHECKER=OFF
cmake --build build-deck --parallel 4
ctest --test-dir build-deck --output-on-failure
df -h .
du -sh build-deck .ccache externals
cmake --build build-deck --target bundle --parallel 4
mapfile -t images < <(find build-deck/bundle -maxdepth 1 -name '*.AppImage')
test "${#images[@]}" -eq 1
release_version=$(python3 tools/mm3d/release_version.py)
mkdir -p artifacts
image="$PWD/artifacts/D4RK-Dekui-${release_version}-Linux-x86_64.AppImage"
cp "${images[0]}" "$image"
check_dir=$(mktemp -d)
trap 'rm -rf -- "$check_dir"' EXIT
(cd "$check_dir" && "$image" --appimage-extract >/dev/null)
appdir="$check_dir/squashfs-root"
cmp recomplauncher.json "$appdir/recomplauncher.json"
python3 -B "$appdir/tools/mm3d/package_setup_check.py"
# Discover the cartridge beside the image even when launched from another directory.
mkdir "$check_dir/portable"
ln "$image" "$check_dir/portable/Dekui.AppImage" || cp "$image" "$check_dir/portable/Dekui.AppImage"
dd if=/dev/zero of="$check_dir/portable/wrong.cci" bs=512 count=1 status=none
if (cd /tmp && APPIMAGE_EXTRACT_AND_RUN=1 "$check_dir/portable/Dekui.AppImage" --prepare) >"$check_dir/standalone.log" 2>&1; then
    exit 1
fi
grep -F 'wrong.cci”. The file does not contain a 3DS cartridge image.' "$check_dir/standalone.log"
if (cd /tmp && env APPIMAGE_EXTRACT_AND_RUN=1 RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$check_dir/data" \
    "$image" --prepare --game="$check_dir/portable/wrong.cci") >"$check_dir/check.log" 2>&1; then
    exit 1
fi
grep -F 'wrong.cci”. The file does not contain a 3DS cartridge image.' "$check_dir/check.log"
test -d "$check_dir/data"
test ! -e "$check_dir/portable/user"
