#!/bin/sh
# Local developer builds only. No packs or cartridge files live in this repository.
set -eu
project="$HOME/Documents/dekui-project"
release="$HOME/Projects/mm3d-dekui/build-macos/bin/Release"
usage() {
    echo 'Usage: ~/dekui [pol | por | rus | ara | jpn | eng]'
    echo '       ~/dekui --check pol    (validate without starting the game)'
    echo '       ~/dekui                (launch with your saved settings)'
}
check=false
if [ "${1:-}" = --check ]; then check=true; shift; fi
if [ "$#" -ne 1 ]; then usage >&2; exit 2; fi
unset DEKUI_PREVIEW_LANGUAGE DEKUI_PREVIEW_PACK
case "$1" in
    pol|pl) code=pl; id=3 ;;
    por|pt|ptbr|pt-BR) code=pt-BR; id=1 ;;
    rus|ru) code=ru; id=2 ;;
    ara|ar) code=ar; id=4 ;;
    eng|en) code=en ;;
    jpn|jp|ja)
        jp="$HOME/Projects/private/dekui-jp"
        if "$check"; then
            exec "$release/mm3d_translation_tests" --japan "$jp/game/mm3d.cci" "$jp/user/"
        fi
        exec "$jp/run.command" ;;
    zh|zho|chi|chn|zh-Hans)
        echo 'Chinese preview needs a compatible US dialogue and font pack. Only the draft DekUI assets are available.' >&2
        exit 1 ;;
    -h|--help|help) usage; exit 0 ;;
    *) usage >&2; exit 2 ;;
esac
cd "$release"
if [ "$code" != en ]; then
    pack="$project/translations/$code"
    if [ ! -f "$pack/romfs/message/us/use.gmsg" ]; then
        echo "Missing translation pack in $pack" >&2
        exit 1
    fi
    if "$check"; then exec ./mm3d_translation_tests "$pack" "$id"; fi
    export DEKUI_PREVIEW_PACK="$pack"
elif "$check"; then
    exec ./mm3d_translation_tests
fi
export DEKUI_PREVIEW_LANGUAGE="$code"
exec ./azahar.app/Contents/MacOS/azahar "$project/game/mm3d.cci"
