// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QString>

namespace MM3D::N64Clock {
// Empty on success. Only decoded sprites are stored, never the selected ROM.
QString Import(const QString& path, const QString& directory);
}
