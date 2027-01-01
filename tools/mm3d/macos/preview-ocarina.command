#!/bin/sh
# Developer build only. Keep the ordinary launcher's config and capture folder.
set -eu
project="$HOME/Documents/dekui-project"
release="$HOME/Projects/mm3d-dekui/build-macos/bin/Release"
profile="$project/ocarina-preview"
app="$release/azahar.app/Contents/MacOS/azahar"
test -x "$app" && test -f "$project/game/mm3d.cci" || exit 1
if grep -qi '^use_custom_storage=true' "$project/user/config/qt-config.ini"; then
    echo "Disable custom storage before running this isolated test."
    exit 1
fi
if [ ! -d "$profile" ]; then
    tmp=$(mktemp -d "$project/ocarina-preview.XXXXXXXX")
    mkdir "$tmp/user"
    for part in sdmc nand sysdata setup load; do
        cp -R "$project/user/$part" "$tmp/user/"
    done
    ln -s "$project/game/mm3d.cci" "$tmp/mm3d.cci"
    mv "$tmp" "$profile"
fi
cd "$profile"
test -f user/setup/ready.json
test -f mm3d.cci
test -d user/sdmc
test ! "$project/user/sdmc" -ef user/sdmc
export DEKUI_OCARINA_PREVIEW_SD="$(pwd -P)/user/sdmc/"
echo "Load a copied file and stand still as human Link to start Zelda's flashback."
if [ "${1:-}" = "--prepare-only" ]; then exit 0; fi
exec "$app" "$(pwd -P)/mm3d.cci"
