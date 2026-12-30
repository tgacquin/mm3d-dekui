// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/scene_resources.h"

namespace MM3D::ClassicTatl {

// The poisoned swamp's middle script is the first-visit camera tour,
// sc1st08_020marsh.jdb. The owl lesson and pond tutorial have their own
// entries. Check this script locally so the relocated Soaring lesson can coexist.
inline bool SkipSwampTour(ResourceBytes::Bytes& scene) {
    using namespace ResourceBytes;
    constexpr size_t script = 0x1b328, scripts = 0x1b6c4, tour = scripts + 8;
    if (!SceneResources::Unpack(scene, 121344) || Read(scene, 0x70) != 0x317 ||
        Read(scene, 0x74) != scripts - 16 || Read(scene, tour) != script - 16 ||
        Read(scene, tour + 4) != 0x0800ffff || Read(scene, tour + 8) != 0x1b5a0 - 16 ||
        Hash(scene, script, 0x1b5a0) != 0x6575d1d410f5a0faULL)
        return false;

    // Use the adjacent scripts' no-spawn marker. No save flag or title card changes.
    Put(scene, tour + 6, 0xffff, 2);
    return true;
}

} // namespace MM3D::ClassicTatl
