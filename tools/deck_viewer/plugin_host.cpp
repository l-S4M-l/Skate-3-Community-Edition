// SPDX-License-Identifier: GPL-3.0-only
// ==== plugins ==== Loading plugin mods and the services the game gives them (plugin_host.hpp).
#include "plugin_host.hpp"

#include "skate3/camera_sweep.hpp"
#include "skate3/collision.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/io/plain_name.hpp"
#include "skate3/online/plugin_signature.hpp"
#include "skate3/replay/studio/json.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <iterator>
#include <sstream>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace skate3::viewer::plugins {
namespace {

const CollisionWorld*& world_ref() { static const CollisionWorld* w = nullptr; return w; }

std::string utf8(const std::filesystem::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }

bool valid_id(const std::string& id) {
    if (id.size() < 2 || id.size() > 64) return false;
    return std::all_of(id.begin(), id.end(), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    });
}

// A sphere swept through the world: the first contact it moves INTO (TU3's rounded-triangle sweep, camera_sweep.hpp, per triangle; a
// triangle it moves away from or along is passed: a walker resting on the ground must be free to walk along it).
int sweep(void*, const float a[3], const float b[3], float radius, S3PluginHit* out) {
    const CollisionWorld* world = world_ref();
    if (!world || !out || !(radius >= 0.f) || !std::isfinite(radius)) return 0;
    for (int i = 0; i < 3; ++i) if (!std::isfinite(a[i]) || !std::isfinite(b[i])) return 0;
    const Vec3 start{a[0], a[1], a[2]};
    const Vec3 delta{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    if (delta.x * delta.x + delta.y * delta.y + delta.z * delta.z < 1e-14f) return 0;
    const float margin = radius + 1e-3f;
    const Vec3 lo{std::min(a[0], b[0]) - margin, std::min(a[1], b[1]) - margin, std::min(a[2], b[2]) - margin};
    const Vec3 hi{std::max(a[0], b[0]) + margin, std::max(a[1], b[1]) + margin, std::max(a[2], b[2]) + margin};
    const auto& triangles = world->asset().triangles;
    float best = 2.f;
    for (const std::uint32_t index : world->query_bounds(lo, hi)) {
        research::FatLineHit hit;
        if (!research::triangle_segment(hit, start, delta, triangles[index].points, radius, 0.f)) continue;
        if (hit.normal.x * delta.x + hit.normal.y * delta.y + hit.normal.z * delta.z >= 0.f) continue;
        const float f = std::clamp(hit.fraction, 0.f, 1.f);
        if (f < best) {
            best = f;
            out->fraction = f;
            out->position[0] = hit.position.x; out->position[1] = hit.position.y; out->position[2] = hit.position.z;
            out->normal[0] = hit.normal.x; out->normal[1] = hit.normal.y; out->normal[2] = hit.normal.z;
        }
    }
    return best <= 1.f ? 1 : 0;
}

} // namespace

S3PluginSkater& skater() { static S3PluginSkater s{}; return s; }

struct Plugin::Impl {
    HMODULE module = nullptr;
    const S3PluginApi* api = nullptr;
    void* instance = nullptr;
    S3PluginHostHud host{};
    std::string id, pack_dir, data_dir, test;
    assets::HudDrawing drawing;

    static void log(void* context, const char* line) {
        const auto* self = static_cast<const Impl*>(context);
        std::cout << "PLUGIN " << (self ? self->id : std::string("?")) << ": " << (line ? line : "") << '\n';
    }
    static void read_skater(void*, S3PluginSkater* out, std::uint32_t size) {
        if (!out) return;
        S3PluginSkater now = skater();
        if (!now.animation) now.animation = "";
        std::memcpy(out, &now, std::min<std::size_t>(size, sizeof now));
    }
    static void draw(void* context, const S3PluginVertex* vertices, std::uint32_t vertex_count, const S3PluginText* texts,
                     std::uint32_t text_count, const char* hud_element) {
        auto* self = static_cast<Impl*>(context);
        if (!self) return;
        auto& d = self->drawing;
        d = {};
        // (a plugin's mistake must not reach the renderer: whole triangles, sane counts, finite numbers)
        const auto finite = [](const float* v, int n) { return std::all_of(v, v + n, [](float f) { return std::isfinite(f); }); };
        if (vertices && vertex_count <= 30000u)
            for (std::uint32_t i = 0; i + 2 < vertex_count; i += 3) {
                const auto* t = vertices + i;
                if (!std::all_of(t, t + 3, [&](const S3PluginVertex& v) { return finite(&v.x, 2) && finite(v.colour, 4); })) continue;
                for (int k = 0; k < 3; ++k) d.corners.push_back({t[k].x, t[k].y, {t[k].colour[0], t[k].colour[1], t[k].colour[2], t[k].colour[3]}});
            }
        if (texts)
            for (std::uint32_t i = 0; i < std::min(text_count, 64u); ++i) {
                const auto& t = texts[i];
                if (!t.text || !finite(&t.x, 3) || !finite(t.colour, 4) || t.size <= 0.f) continue;
                d.texts.push_back({t.x, t.y, t.size, {t.colour[0], t.colour[1], t.colour[2], t.colour[3]}, std::string(t.text, strnlen(t.text, 256))});
            }
        if (hud_element) d.element = hud_element;
    }
};

Plugin::Plugin(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
Plugin::~Plugin() {
    if (impl_->api && impl_->instance && impl_->api->destroy) impl_->api->destroy(impl_->instance);
    if (impl_->module) FreeLibrary(impl_->module);
}
void Plugin::set_setting(const std::string& key, int index) {
    if (impl_->api && impl_->instance && impl_->api->set_setting) impl_->api->set_setting(impl_->instance, key.c_str(), static_cast<std::uint32_t>(std::max(index, 0)));
}
S3PluginOutput Plugin::frame(const S3PluginFrame& in) {
    S3PluginOutput out{};
    impl_->drawing = {};
    if (impl_->api && impl_->instance && impl_->api->frame) impl_->api->frame(impl_->instance, &in, &out);
    out.hud[sizeof out.hud - 1] = 0;
    return out;
}

const assets::HudDrawing& Plugin::drawing() const { return impl_->drawing; }

std::vector<std::filesystem::path> roots(const std::vector<std::filesystem::path>& given, const std::filesystem::path& exe_dir) {
    if (!given.empty()) return given;
    std::vector<std::filesystem::path> r;
    if (!exe_dir.empty()) r.push_back(exe_dir / "plugins");
    r.push_back(std::filesystem::path("local") / "plugins");
    return r;
}

namespace {
std::string read(const std::filesystem::path& file) {
    skate3::io::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// Why the pack's code may not run (empty: it may). A plugin runs with the player's rights, so a public build runs only code signed with
// the Community Edition release key (its public half: launcher/backend/release_signing.py), or, for a developer, what the launcher's own
// switch lets in (SCE_ALLOW_UNSIGNED_PLUGINS=1). A checkout's build also runs its own plugins, built without the key.
std::string refused(const std::filesystem::path& dll) {
    const auto key = online::key_from_hex("58a61a7a4a49d7d2ddadda6602ca1d6895516675bdc1fe8fb794e6ba49dccf33");
    const auto why = online::plugin_signature_problem(read(dll), read(std::filesystem::path(dll) += ".sig"), *key);
#ifdef SKATE3_PLAYTEST_BUILD
    char* e = nullptr;
    std::size_t n = 0;
    const bool allowed = _dupenv_s(&e, &n, "SCE_ALLOW_UNSIGNED_PLUGINS") == 0 && e && std::string_view(e) == "1";
    std::free(e);
    if (!allowed) return why;
#endif
    if (!why.empty()) std::cout << "PLUGIN " << dll.string() << " is run unsigned: " << why << '\n';
    return {};
}

std::unique_ptr<Plugin> open(const std::filesystem::path& folder, const std::filesystem::path& data_root, std::string& problem) {
    namespace json = skate3::replay::studio::json;
    std::error_code ec;
    const auto info_path = folder / "info.json";
    if (!skate3::io::is_regular_file(info_path, ec)) return nullptr;
    json::Value info;
    try {
        info = json::parse(read(info_path));
    } catch (const std::exception& e) { problem = std::string("info.json: ") + e.what(); return nullptr; }
    if (!info.is_object() || info.string("type") != "plugin") return nullptr; // (not a plugin pack)
    auto impl = std::make_unique<Plugin::Impl>();
    impl->id = info.string("id");
    if (!valid_id(impl->id)) { problem = "info.json has no usable id (2-64 of a-z 0-9 - _ .)"; return nullptr; }
    const auto dll = std::filesystem::absolute(folder / "mod" / "plugin.dll", ec);
    if (!skate3::io::is_regular_file(dll, ec)) { problem = "no mod/plugin.dll"; return nullptr; }
    if (const auto why = refused(dll); !why.empty()) { problem = "mod/plugin.dll: " + why; return nullptr; }
    // what it needs comes from System32 only: the signature is this one file's, not another DLL's beside it (or in the working folder)
    impl->module = LoadLibraryExW(dll.wstring().c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!impl->module) { problem = "mod/plugin.dll did not load (Windows error " + std::to_string(GetLastError()) + ")"; return nullptr; }
    const auto entry = reinterpret_cast<S3PluginGetApi>(reinterpret_cast<void*>(GetProcAddress(impl->module, S3PLUGIN_ENTRY)));
    impl->api = entry ? entry(S3PLUGIN_ABI_VERSION) : nullptr;
    if (!impl->api || impl->api->abi_version != S3PLUGIN_ABI_VERSION || impl->api->size < sizeof(S3PluginApi) || !impl->api->create ||
        !impl->api->frame) {
        FreeLibrary(impl->module);
        impl->module = nullptr;
        problem = "mod/plugin.dll is not a plugin for this game (plugin ABI " + std::to_string(S3PLUGIN_ABI_VERSION) + ")";
        return nullptr;
    }
    impl->pack_dir = utf8(std::filesystem::absolute(folder, ec));
    impl->data_dir = utf8(std::filesystem::absolute(data_root / "mod-data" / impl->id, ec));
    {
        char* e = nullptr;
        std::size_t n = 0;
        if (_dupenv_s(&e, &n, "SKATE3_PLUGIN_TEST") == 0 && e) impl->test = e;
        std::free(e);
    }
    auto& host = impl->host.host;
    host.abi_version = S3PLUGIN_ABI_VERSION;
    host.size = sizeof(S3PluginHostHud);
    host.context = impl.get();
    host.log = &Plugin::Impl::log;
    host.sweep = &sweep;
    host.pack_dir = impl->pack_dir.c_str();
    host.data_dir = impl->data_dir.c_str();
    host.test = impl->test.c_str();
    impl->host.skater = &Plugin::Impl::read_skater;
    impl->host.draw = &Plugin::Impl::draw;
    impl->instance = impl->api->create(&host);
    if (!impl->instance) {
        FreeLibrary(impl->module);
        impl->module = nullptr;
        problem = "the plugin did not start";
        return nullptr;
    }
    std::vector<Setting> settings; // the plugin's rows (its table lives as long as the DLL)
    for (std::uint32_t i = 0; impl->api->settings && i < impl->api->setting_count && i < 64; ++i) {
        const auto& s = impl->api->settings[i];
        if (!s.key || !s.title || !s.values) continue;
        Setting row;
        row.key = s.key;
        row.title = s.title;
        std::istringstream values(s.values);
        for (std::string v; std::getline(values, v, '\n');) row.values.push_back(v);
        if (row.values.empty()) continue;
        row.default_index = static_cast<int>(std::min<std::size_t>(s.default_index, row.values.size() - 1));
        settings.push_back(std::move(row));
    }
    const std::string plugin_version = impl->api->version ? impl->api->version : "";
    auto plugin = std::make_unique<Plugin>(std::move(impl));
    plugin->id = info.string("id");
    plugin->name = info.string("name", plugin->id);
    plugin->version = info.string("version", plugin_version);
    plugin->author = info.string("author", "Unknown");
    plugin->description = info.string("description");
    plugin->default_on = info.boolean("default_on", false);
    plugin->on_screen_help = info.boolean("on_screen_help", false);
    plugin->folder = folder;
    plugin->settings = std::move(settings);
    return plugin;
}
} // namespace

const std::vector<std::unique_ptr<Plugin>>& load(const std::vector<std::filesystem::path>& folders, const std::filesystem::path& data_root) {
    static const std::vector<std::unique_ptr<Plugin>> found = [&] {
        std::vector<std::unique_ptr<Plugin>> list;
        for (const auto& root : folders) {
            std::error_code ec;
            if (root.empty() || !skate3::io::is_directory(root, ec)) continue;
            std::vector<std::filesystem::path> candidates;
            if (skate3::io::is_regular_file(root / "info.json", ec)) candidates.push_back(root);
            std::vector<std::filesystem::path> sub;
            for (skate3::io::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
                std::error_code fe;
                if (skate3::io::is_directory(it->path(), fe) && skate3::io::plain_name(it->path().filename())) sub.push_back(it->path());
            }
            std::sort(sub.begin(), sub.end());
            candidates.insert(candidates.end(), sub.begin(), sub.end());
            for (const auto& folder : candidates) {
                std::string problem;
                auto plugin = open(folder, data_root, problem);
                if (!problem.empty()) std::cout << "PLUGIN pack " << folder.filename().string() << " not loaded: " << problem << '\n';
                if (!plugin) continue;
                if (std::any_of(list.begin(), list.end(), [&](const auto& p) { return p->id == plugin->id; })) {
                    std::cout << "PLUGIN pack " << folder.filename().string() << ": " << plugin->id << " is already loaded (skipped)\n";
                    continue;
                }
                std::cout << "PLUGIN \"" << plugin->name << "\" " << plugin->version << " (" << plugin->id << ") from " << folder.string() << ", "
                          << plugin->settings.size() << " settings\n";
                list.push_back(std::move(plugin));
            }
        }
        if (list.empty()) std::cout << "PLUGIN none installed\n";
        return list;
    }();
    return found;
}

void set_world(const CollisionWorld* world) { world_ref() = world; }

MouseCapture::~MouseCapture() { release(); }
void MouseCapture::release() {
    if (!held_) return;
    held_ = false;
    ClipCursor(nullptr);
    while (ShowCursor(TRUE) < 0) {}
}
std::array<float, 2> MouseCapture::update(void* window, bool want) {
    const auto hwnd = static_cast<HWND>(window);
    const bool front = hwnd && GetForegroundWindow() == hwnd && !IsIconic(hwnd);
    RECT client{};
    if (!want || !front || !GetClientRect(hwnd, &client) || client.right <= 0 || client.bottom <= 0) { release(); return {0.f, 0.f}; }
    POINT centre{client.right / 2, client.bottom / 2}, a{0, 0}, b{client.right, client.bottom};
    ClientToScreen(hwnd, &centre);
    ClientToScreen(hwnd, &a);
    ClientToScreen(hwnd, &b);
    const RECT clip{a.x, a.y, b.x, b.y};
    if (!held_) {
        held_ = true;
        while (ShowCursor(FALSE) >= 0) {}
        ClipCursor(&clip);
        SetCursorPos(centre.x, centre.y);
        return {0.f, 0.f};
    }
    POINT now{};
    GetCursorPos(&now);
    const std::array<float, 2> moved{static_cast<float>(now.x - centre.x), static_cast<float>(now.y - centre.y)};
    ClipCursor(&clip);
    SetCursorPos(centre.x, centre.y);
    return moved;
}

} // namespace skate3::viewer::plugins
