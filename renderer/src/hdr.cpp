// ==== hdr ==== what Windows says about the window's screen (render/hdr.hpp)
#include "skate3/render/hdr.hpp"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dxgi1_6.h>
#include <cwchar>
#include <vector>

namespace skate3::render {
namespace {
IDXGIFactory1* make_factory() {
    IDXGIFactory1* f = nullptr;
    return SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f))) ? f : nullptr;
}
// Windows' SDR brightness on `screen` (a GDI device name) in nits; 0: unknown
float sdr_white_of(const wchar_t* screen) {
    UINT32 path_count = 0, mode_count = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &path_count, &mode_count) != ERROR_SUCCESS) return 0.f;
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(path_count);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(mode_count);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths.data(), &mode_count, modes.data(), nullptr) != ERROR_SUCCESS) return 0.f;
    for (UINT32 i = 0; i < path_count; ++i) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
        source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof source, paths[i].sourceInfo.adapterId, paths[i].sourceInfo.id};
        if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS || std::wcscmp(source.viewGdiDeviceName, screen) != 0) continue;
        DISPLAYCONFIG_SDR_WHITE_LEVEL white{};
        white.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL, sizeof white, paths[i].targetInfo.adapterId, paths[i].targetInfo.id};
        if (DisplayConfigGetDeviceInfo(&white.header) == ERROR_SUCCESS) return static_cast<float>(white.SDRWhiteLevel) * .08f; // 1000 = 80 nits
    }
    return 0.f;
}
} // namespace

ScreenHdr query_screen_hdr(void* hwnd) {
    ScreenHdr out;
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof monitor;
    if (!GetMonitorInfoW(MonitorFromWindow(static_cast<HWND>(hwnd), MONITOR_DEFAULTTONEAREST), &monitor)) return out;
    IDXGIFactory1* factory = make_factory();
    IDXGIAdapter1* adapter = nullptr;
    for (UINT a = 0; factory && factory->EnumAdapters1(a, &adapter) == S_OK; ++a) {
        IDXGIOutput* output = nullptr;
        for (UINT o = 0; adapter->EnumOutputs(o, &output) == S_OK; ++o) {
            IDXGIOutput6* output6 = nullptr;
            DXGI_OUTPUT_DESC1 desc{};
            if (SUCCEEDED(output->QueryInterface(IID_PPV_ARGS(&output6))) && SUCCEEDED(output6->GetDesc1(&desc)) &&
                std::wcscmp(desc.DeviceName, monitor.szDevice) == 0) {
                out.enabled = desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
                out.peak = desc.MaxLuminance;
            }
            if (output6) output6->Release();
            output->Release();
        }
        adapter->Release();
    }
    if (factory) factory->Release();
    if (out.enabled) out.sdr_white = sdr_white_of(monitor.szDevice);
    return out;
}

ScreenWatch::~ScreenWatch() { if (factory_) static_cast<IDXGIFactory1*>(factory_)->Release(); }
bool ScreenWatch::changed(void* hwnd) {
    const long long now = static_cast<long long>(GetTickCount64());
    if (factory_ && now - looked_ < 250) return false;
    looked_ = now;
    auto* factory = static_cast<IDXGIFactory1*>(factory_);
    void* const monitor = MonitorFromWindow(static_cast<HWND>(hwnd), MONITOR_DEFAULTTONEAREST);
    const bool focused = GetForegroundWindow() == static_cast<HWND>(hwnd);
    const bool stale = !factory || !factory->IsCurrent(); // Windows' own sign that a screen or its HDR changed
    const bool changed = stale || monitor != monitor_ || (focused && !focused_);
    if (stale) {
        if (factory) factory->Release();
        factory_ = make_factory();
    }
    monitor_ = monitor;
    focused_ = focused;
    return changed;
}

} // namespace skate3::render
