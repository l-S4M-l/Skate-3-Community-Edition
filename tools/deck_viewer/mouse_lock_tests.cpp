// The mouse in gameplay (mouse_lock.hpp) with the front window, the cursor and its clip faked, on a window that is never shown: hidden in
// gameplay without a click and after every way out of a menu, shown in menus, behind another window and with Mouse Lock off.
#include <windows.h>
#include <commctrl.h>
#include <cstdio>

namespace {
HWND front = nullptr;
bool shown = true, clipped = false;
POINT mouse{50, 50};
RECT clip{};
HWND fake_front() { return front; }
HCURSOR fake_cursor(HCURSOR c) { shown = c != nullptr; return nullptr; }
BOOL fake_clip(const RECT* r) { clipped = r != nullptr; if (r) clip = *r; return TRUE; }
BOOL fake_get_clip(RECT* r) { *r = clip; return TRUE; }
BOOL fake_position(POINT* p) { *p = mouse; return TRUE; }
LRESULT CALLBACK game_window(HWND w, UINT m, WPARAM a, LPARAM b) { // its class cursor: the arrow
    if (m == WM_SETCURSOR) { shown = true; return TRUE; }
    return DefWindowProcW(w, m, a, b);
}
} // namespace
#define GetForegroundWindow fake_front
#define SetCursor fake_cursor
#define ClipCursor fake_clip
#define GetClipCursor fake_get_clip
#define GetCursorPos fake_position
#include "mouse_lock.hpp"

int main() {
    WNDCLASSW c{};
    c.lpfnWndProc = game_window;
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"skate3-mouse-lock-tests";
    RegisterClassW(&c);
    const HWND window = CreateWindowExW(0, c.lpszClassName, L"", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr, c.hInstance, nullptr);
    if (!window) { std::printf("FAIL no window\n"); return 1; }
    const HWND other = GetDesktopWindow();
    int failures = 0;
    const auto check = [&](bool ok, const char* what) { std::printf("%s %s\n", ok ? "ok  " : "FAIL", what); failures += !ok; };
    const auto move = [&] { SendMessageW(window, WM_SETCURSOR, reinterpret_cast<WPARAM>(window), MAKELPARAM(HTCLIENT, WM_MOUSEMOVE)); };
    const auto click = [&] { SendMessageW(window, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(50, 50)); };
    {
        skate3::viewer::host::MouseLock lock(window);
        const auto frame = [&](bool menu, bool enabled = true) { lock.set_enabled(enabled); lock.set_menu(menu); lock.tick(); };
        front = window;
        frame(true);
        check(shown && !clipped, "a menu: the cursor is there");
        frame(false);
        check(!shown && !clipped, "into gameplay with no click and a still mouse: hidden, not confined");
        move();
        check(!shown, "hidden when it moves too");
        frame(true);
        check(shown, "the pause menu: shown at once");
        move();
        check(shown, "and when it moves");
        frame(false);
        click();
        check(!shown && clipped && lock.locked(), "a click in gameplay locks it");
        frame(true);
        check(shown && !clipped, "the pause menu lets go of the lock");
        frame(false);
        check(!shown && clipped, "and gameplay takes it again");

        // the report: paused, over to another window, back with a click on the paused game, then out of the menu
        frame(true);
        front = other;
        SendMessageW(window, WM_ACTIVATE, WA_INACTIVE, 0);
        frame(true);
        front = window;
        click();
        frame(true);
        check(shown && !clipped, "back in the paused game: shown");
        frame(false);
        move();
        check(!shown, "out of the pause menu after another window: hidden");

        click();
        front = other;
        SendMessageW(window, WM_ACTIVATE, WA_INACTIVE, 0);
        frame(false);
        move();
        check(shown && !clipped, "another window in front of the game being played: shown and free");
        front = window;
        frame(false);
        check(!shown, "back in the game: hidden with no click");

        frame(false, false);
        move();
        check(shown, "Mouse Lock off: shown in gameplay");
        mouse = {500, 500};
        frame(false);
        check(shown, "a cursor that is not over the picture is left alone");
    }
    DestroyWindow(window);
    std::printf("%s\n", failures ? "FAILED" : "passed");
    return failures != 0;
}
