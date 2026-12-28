// SPDX-License-Identifier: GPL-3.0-only
// ==== chowder ==== Chowder.sce (user, 2026-12-28: "it should be a sce mod btw"): this pack is only the mod's place on Game Settings > Mods. The
// look itself is in the game's own shader (renderer/shaders/map.frag s3_chowder), compiled in only while the mod `chowder` is on (main.cpp).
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
