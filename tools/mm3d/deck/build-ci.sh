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
python3 tools/mm3d/package_deck.py "${images[0]}" "artifacts/Dekui-${release_version}-Linux-x86_64.tar.gz"
df -h .
cp "${images[0]}" "artifacts/Dekui-${release_version}-Linux-x86_64.AppImage"
# Exercise the same unpacked entry point the launcher uses, without FUSE or a display.
check_dir=$(mktemp -d)
tar -xzf "artifacts/Dekui-${release_version}-Linux-x86_64.tar.gz" -C "$check_dir"
appdir="$check_dir/dekui"
cmp recomplauncher.json "$appdir/recomplauncher.json"
python3 -B "$appdir/tools/mm3d/package_setup_check.py"
dd if=/dev/zero of="$check_dir/wrong.cci" bs=512 count=1 status=none
if (cd /tmp && env -u APPIMAGE APPDIR="$appdir" RECOMPLAUNCHER=1 RECOMPLAUNCHER_DATA="$check_dir/data" \
    "$appdir/AppRun" --prepare --game="$check_dir/wrong.cci") >"$check_dir/check.log" 2>&1; then
    exit 1
fi
grep -F 'wrong.cci”. The file does not contain a 3DS cartridge image.' "$check_dir/check.log"
test -d "$check_dir/data"
test ! -e "$appdir/usr/bin/user"
