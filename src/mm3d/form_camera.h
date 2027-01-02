// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// The form camera hooks share one set of follow parameters. Keep the
// state for each transition separate so a previous shot cannot own a new one.
#include "mm3d/camera_follow.h"
#include "mm3d/camera_arrival.h"
#include "mm3d/camera_return.h"
#include "mm3d/deku_camera.h"
