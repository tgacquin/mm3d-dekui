// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <cmath>

namespace MM3D::NotebookPortrait {

// QuestPlate's char_seal_anim uses four full rows of icon_item_menu00 and
// the right half of the preceding row. Coordinates are in source texels.
inline bool IsCell(float x, float y, float width, float height) {
    const auto near = [](float a, float b) { return std::abs(a - b) < .02f; };
    if (!near(width, 32) || !near(height, 32)) return false;
    const float column = std::round(x / 32);
    const float row = std::round((y - 346) / 32);
    return column >= 0 && column < 16 && row >= 0 && row < 5 &&
           (row > 0 || column >= 8) && near(x, column * 32) && near(y, 346 + row * 32);
}

} // namespace MM3D::NotebookPortrait
