// SPDX-License-Identifier: GPL-3.0-only
// ==== mirrored world ==== MirroredWorld.sce (user, 2026-12-23: "make a sce mod btw"): this pack is only the mod's place on Game Settings >
// Mods. The mirrored world itself is the game's (tools/deck_viewer/mirror_world.hpp), as a demo recorded in it plays back in it without
// the pack; a map loads mirrored while the mod `mirrored-world` is on (main.cpp mirror_world).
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
