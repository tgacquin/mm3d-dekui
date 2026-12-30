// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QString>

namespace MM3D::N64Clock {
// Empty on success. Only decoded sprites are stored, never the selected ROM.
QString Import(const QString& path, const QString& directory);
// Find a complete set in a texture pack folder or ZIP. Keep originals separate.
QString ImportHd(const QString& path, const QString& texture_directory);
}
