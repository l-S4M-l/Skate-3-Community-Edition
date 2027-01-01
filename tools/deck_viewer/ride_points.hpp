// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Your own PC's additions to the ride: compiled in when local/host/ride_local.hpp is there (as viewer/examples/host_points.hpp, whose folder
// CMake finds). Without it these are empty.
#if __has_include("ride_local.hpp")
#include "ride_local.hpp"
#else
#define S3_RIDE_PICK(id, key, index)
#define S3_RIDE_OPTIONS 0u
#define S3_RIDE_CONTACT
#define S3_RIDE_FLAGS
#define S3_RIDE_GROUND
#define S3_RIDE_SAME true
#define S3_RIDE_FRAME(shown)
#endif
