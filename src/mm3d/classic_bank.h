// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include "mm3d/resource_bytes.h"

namespace MM3D::ClassicBank {
inline std::atomic_bool requested{}, enabled{};

// Publish the new storefront, rear wall and collision together or leave all inputs intact.
bool Prepare(ResourceBytes::Bytes& west, ResourceBytes::Bytes& south, ResourceBytes::Bytes& scene,
             ResourceBytes::Bytes& north, ResourceBytes::Bytes& east);
bool PrepareSchedule(ResourceBytes::Bytes& schedule);
} // namespace MM3D::ClassicBank
