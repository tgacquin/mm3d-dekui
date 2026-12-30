// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QString>

namespace MM3D::N64Clock {
// A US ROM, ZIP or pack folder installs one validated clock. Empty on success.
QString Import(const QString& path, const QString& directory);
}
