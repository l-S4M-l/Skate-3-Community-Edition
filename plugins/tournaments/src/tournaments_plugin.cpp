// SPDX-License-Identifier: GPL-3.0-only
// ==== tournament ==== Tournaments.sce (user, 2026-12-23: "add it as a sce tho that shows it cause most people don't need this"): this
// pack only shows the mod. Tournaments themselves are the game's (tools/deck_viewer/tournament_screen.hpp), as whoever joins one needs
// them without the pack; a host's "Start a Tournament" is there while the mod `tournaments` runs (main.cpp set_tournament_rows).
#include "skate3/modding/plugin_abi.h"

#include <cstdint>

namespace {

void* create(const S3PluginHost*) {
    static int instance; // (the game asks for one; nothing is in it)
    return &instance;
}
void destroy(void*) {}
void set_setting(void*, const char*, std::uint32_t) {}
void frame(void*, const S3PluginFrame*, S3PluginOutput*) {}

const S3PluginApi kApi = {S3PLUGIN_ABI_VERSION, sizeof(S3PluginApi), "1.0.0", 0, nullptr, create, destroy, set_setting, frame};

} // namespace

extern "C" __declspec(dllexport) const S3PluginApi* s3_plugin_api(std::uint32_t host_abi_version) {
    return host_abi_version == S3PLUGIN_ABI_VERSION ? &kApi : nullptr;
}
