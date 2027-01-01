// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Your own PC's additions to the game: compiled in when local/host/host_local.hpp is there (local/ is ignored by Git; tools/deck_viewer/CMakeLists.txt).
// Without it these are empty. Each frame, each tick, a word on a checked demo, and last over the frame's UI.
#if __has_include("host_local.hpp")
#include "host_local.hpp"
#else
#define S3_HOST_FRAME
#define S3_HOST_TICK
#define S3_HOST_DEMO(file) std::string()
#define S3_HOST_UI(vertices, batches)
#endif
