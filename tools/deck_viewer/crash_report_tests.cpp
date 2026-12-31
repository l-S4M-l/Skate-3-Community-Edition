// ==== crash report ==== crash_report.hpp: this program crashes copies of itself, each in another way, and reads what they left: the
// report, the log's copy, the exit code, and whether the window's program was started with the report's name (this program stands in for it).
// With CRASH_REPORT_TEST_PLUGIN this file is crash_report_test_plugin.dll: a plugin with a C runtime of its own, which crashes too.
#include "crash_report.hpp"

#include <windows.h>
#include <intrin.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#ifdef CRASH_REPORT_TEST_PLUGIN
#pragma warning(disable : 4297) // (a function that promised not to throw does: the point of it)
namespace {
void bad_write() { volatile std::uintptr_t bad = 0x10; *reinterpret_cast<volatile int*>(bad) = 1; }
void gives_up() noexcept { throw std::runtime_error("a promise broken"); }
} // namespace

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, void*) {
    if (reason == DLL_PROCESS_ATTACH && GetEnvironmentVariableW(L"CRASH_IN_DLLMAIN", nullptr, 0)) bad_write();
    return TRUE;
}

extern "C" __declspec(dllexport) void run_plugin(const char* what) {
    const std::string way = what;
    if (way == "bad") bad_write();
    if (way == "abort") std::abort();
    if (way == "throw") throw std::runtime_error("nobody caught it");
    if (way == "noexcept") gives_up();
    if (way == "fastfail") __fastfail(FAST_FAIL_STACK_COOKIE_CHECK_FAILURE); // (as /GS does)
    if (way == "corrupt") { // writes over what the heap keeps before a block
        auto* const block = static_cast<volatile char*>(std::malloc(64));
        for (int i = -16; i < 0; ++i) block[i] = 0x41;
        std::free(const_cast<char*>(block));
    }
    if (way == "ownthread") WaitForSingleObject(CreateThread(nullptr, 0, [](void*) -> DWORD { bad_write(); return 0; }, nullptr, 0, nullptr), INFINITE);
    if (way == "filter") SetUnhandledExceptionFilter([](EXCEPTION_POINTERS*) -> LONG { return EXCEPTION_CONTINUE_SEARCH; });
}
#else

namespace fs = std::filesystem;

namespace {

int failures = 0;
void check(bool ok, const std::string& what) {
    if (!ok) std::printf("FAIL %s\n", what.c_str()), ++failures;
}
std::string read(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
fs::path this_program() {
    wchar_t path[32768];
    GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return path;
}

#pragma warning(disable : 4717) // (recursive on all control paths: the point of it)
__declspec(noinline) int use_up_the_stack(volatile char* above) {
    volatile char here[4096];
    here[0] = above[0];
    return use_up_the_stack(here) + here[0];
}
struct Base {
    Base() { call(); }
    virtual ~Base() = default;
    void call() { run(); }
    virtual void run() = 0;
};
struct Derived : Base {
    void run() override {}
};
// __declspec(noinline): a frame the report must show between the crash and main
__declspec(noinline) void crash(const std::string& way) {
    volatile std::uintptr_t bad = 0x10;
    if (way == "read") std::printf("%d", *reinterpret_cast<volatile int*>(bad));
    if (way == "write") *reinterpret_cast<volatile int*>(bad) = 1;
    if (way == "nowhere") { bad = 0; reinterpret_cast<void (*)()>(bad)(); }
    if (way == "stack") { volatile char start[16]{}; std::printf("%d", use_up_the_stack(start)); }
    if (way == "thread") std::thread([] { throw std::runtime_error("the disc fell out"); }).join();
    if (way == "purecall") Derived{};
    if (way == "argument") { char small[2]; strcpy_s(small, "too long"); }
    if (way == "heap") { HeapLock(GetProcessHeap()); *reinterpret_cast<volatile int*>(bad) = 1; } // (as a crash inside malloc)
    if (way == "loader") { // (as a crash while a DLL loads)
        ULONG_PTR cookie = 0;
        reinterpret_cast<LONG(NTAPI*)(ULONG, ULONG*, ULONG_PTR*)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "LdrLockLoaderLock"))(0, nullptr, &cookie);
        *reinterpret_cast<volatile int*>(bad) = 1;
    }
    if (way == "two") {
        std::thread other([] { volatile std::uintptr_t b = 0x20; *reinterpret_cast<volatile int*>(b) = 1; });
        *reinterpret_cast<volatile int*>(bad) = 1;
        other.join();
    }
    if (way == "fastfail") __fastfail(FAST_FAIL_FATAL_APP_EXIT);
    if (way == "exit") Sleep(1500);
}

void run_plugin(const std::string& way, const fs::path& folder) {
    const fs::path dll = folder / "some-pack" / "mod" / "plugin.dll";
    fs::create_directories(dll.parent_path());
    fs::copy_file(this_program().parent_path() / "crash_report_test_plugin.dll", dll);
    if (way == "dllmain") SetEnvironmentVariableW(L"CRASH_IN_DLLMAIN", L"1");
    const HMODULE plugin = LoadLibraryW(dll.c_str());
    const auto run = reinterpret_cast<void (*)(const char*)>(GetProcAddress(plugin, "run_plugin"));
    if (!run) return;
    run(way.c_str());
    crash_report::keep_filter(); // (as main.cpp once its plugins are loaded)
    if (way == "filter") crash("write");
}

// The game's window, on the tests' own desktop: it answers for a while, then not.
void freeze(const std::string& way) {
    const HWND window = CreateWindowExW(0, L"STATIC", L"game", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 200, 200, nullptr, nullptr, nullptr, nullptr);
    const auto answer = [](DWORD ms) {
        for (const ULONGLONG until = GetTickCount64() + ms; GetTickCount64() < until; Sleep(10))
            for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    };
    answer(1500);
    if (way == "freeze-closing" || way == "freeze-watchdog") ShowWindow(window, SW_HIDE);
    if (way == "freeze-killed") Sleep(INFINITE);
    Sleep(11000);
    if (way == "freeze-crash") crash("write");
    if (way == "freeze-watchdog") TerminateProcess(GetCurrentProcess(), 0); // (as game_closing.hpp)
    if (way == "freeze-back") answer(2500); // (then ended by something else: no report)
    if (way == "freeze-closing") crash_report::ended();
}

int child(std::string way, const fs::path& folder, bool window, bool launcher) {
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    crash_report::install({folder / "crash-reports", folder / "last_run.log", launcher ? this_program() : folder / "launcher.exe", window, 3000, way.starts_with("freeze") ? 3000u : 60000u});
    if (way == "fastfail-early") __fastfail(FAST_FAIL_FATAL_APP_EXIT);
    crash_report::set_build("123456");
#pragma warning(suppress : 4996)
    if (!_wfreopen((folder / "last_run.log").c_str(), L"wb", stdout)) return 98; // (the game writes to its log until the end: playtest_layout.hpp redirect_output)
    std::printf("the run's log\n");
    std::fflush(stdout);
    crash_report::set_filter([](EXCEPTION_POINTERS* e) -> LONG { // as the game's own (main.cpp)
        std::printf("CRASH line first\n");
        std::fflush(stdout);
        crash_report::write(e);
        return EXCEPTION_CONTINUE_SEARCH;
    });
    if (way.ends_with("-old")) way.resize(way.size() - 4);
    if (way.starts_with("plugin-")) return run_plugin(way.substr(7), folder), 0;
    if (way.starts_with("freeze")) return freeze(way), 0;
    if (way == "error") return crash_report::closed_with_error("Vulkan: out of memory\n\nClose other games.", 1) ? 7 : 8;
    std::thread([] { Sleep(INFINITE); }).detach(); // a second thread for the list
    crash(way);
    return 0;
}

// The copies of this program (the watchers, the window's stand-in) that run now, or only those one process started.
std::vector<DWORD> copies(DWORD of = 0) {
    std::vector<DWORD> found;
    const std::wstring self = this_program().filename().wstring();
    const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W p{};
    p.dwSize = sizeof p;
    for (BOOL more = Process32FirstW(list, &p); more; more = Process32NextW(list, &p))
        if (p.th32ProcessID != GetCurrentProcessId() && self == p.szExeFile && (!of || p.th32ParentProcessID == of)) found.push_back(p.th32ProcessID);
    CloseHandle(list);
    return found;
}
bool all_gone(int ms) {
    for (; ms > 0 && !copies().empty(); ms -= 20) Sleep(20);
    return copies().empty();
}

struct Result { DWORD code = 0; std::string report, opened, while_frozen; int reports = 0, logs = 0, windows = 0, other_files = 0; ULONGLONG took = 0; bool alone = false; };

wchar_t desktop_name[40]; // a desktop of its own: nothing shows on the screen of whoever runs the tests
HDESK desktop() {
    swprintf_s(desktop_name, L"s3ce-crash-test-%lu", GetCurrentProcessId());
    static const HDESK own = CreateDesktopW(desktop_name, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    return own;
}

// killed: it stopped answering, and is ended with that code once its report is there
Result run(const std::string& way, bool window, int killed = -1) {
    const fs::path folder = fs::temp_directory_path() / ("s3ce-crash-test-" + std::to_string(GetCurrentProcessId())) / (way + (window ? "-window" : ""));
    fs::create_directories(folder);
    std::ofstream(folder / "last_run.log", std::ios::binary) << "the last session's log\n";
    fs::last_write_time(folder / "last_run.log", fs::file_time_type::clock::now() - std::chrono::minutes(1));
    std::wstring command = L"\"" + this_program().wstring() + L"\" --child " + fs::path(way).wstring() + L" \"" + folder.wstring() + L"\"" + (window ? L" window" : L"");
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.lpDesktop = desktop_name;
    PROCESS_INFORMATION pi{};
    Result r;
    const ULONGLONG began = GetTickCount64();
    if (!desktop() || !CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return r;
    std::error_code none;
    if (way.starts_with("freeze")) {
        Sleep(way.starts_with("freeze-c") || way == "freeze-watchdog" ? 10500 : 11000);
        for (const auto& e : fs::directory_iterator(folder / "crash-reports", none)) if (e.path().extension() == ".txt") r.while_frozen = read(e.path());
        check(WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT, way + ": the game lives on");
        if (killed >= 0) TerminateProcess(pi.hProcess, static_cast<UINT>(killed));
    }
    if (WaitForSingleObject(pi.hProcess, 30000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 99);
    r.took = GetTickCount64() - began;
    GetExitCodeProcess(pi.hProcess, &r.code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    r.alone = all_gone(10000);
    for (const auto& e : fs::directory_iterator(folder / "crash-reports", none)) {
        if (e.path().extension() == ".txt") r.report = read(e.path()), ++r.reports;
        else if (e.path().extension() == ".log") ++r.logs;
        else if (e.path().extension() == ".opened") r.opened = read(e.path()), ++r.windows;
        else ++r.other_files;
    }
    check(r.alone, way + ": nothing of it runs on");
    check(r.windows == (window && r.reports ? 1 : 0), way + ": windows opened: " + std::to_string(r.windows));
    check(!r.other_files, way + ": no other file is left");
    if (r.windows) check(r.opened.starts_with("crash-") && r.opened.find(way == "fastfail-early" ? ".txt: " : ".txt: the run's log\n") != std::string::npos && r.opened.find("last session") == std::string::npos, way + ": the window got the report: " + r.opened);
    if (r.windows && r.report.find("STACK OF THE CRASHED THREAD") != std::string::npos) check(r.opened.find("CRASH line first\n") != std::string::npos, way + ": the log goes to its end");
    fs::remove_all(folder.parent_path(), none);
    return r;
}

struct Box { bool came = false, stayed = false, ended = false; std::wstring text; int windows = 0; ULONGLONG after = 0; };
// while_up: what happens to the game while its box is there, instead of a click on OK
Box run_with_box(const std::string& way, bool launcher = false, void (*while_up)(HANDLE game, const fs::path& folder) = nullptr) {
    const fs::path folder = fs::temp_directory_path() / ("s3ce-crash-box-" + std::to_string(GetCurrentProcessId())) / way;
    fs::create_directories(folder);
    if (way.ends_with("nofolder")) std::ofstream(folder / "crash-reports") << "a file is in the way";
    std::wstring command = L"\"" + this_program().wstring() + L"\" --child " + fs::path(way.substr(0, way.find("-nofolder"))).wstring() + L" \"" + folder.wstring() + (launcher ? L"\" window" : L"\" box");
    const HDESK own = desktop();
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.lpDesktop = desktop_name;
    PROCESS_INFORMATION pi{};
    Box b;
    const ULONGLONG began = GetTickCount64();
    if (own && CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        const auto box = [&] {
            HWND found = nullptr; // (the game's, or its watcher's)
            EnumDesktopWindows(own, [](HWND w, LPARAM p) -> BOOL {
                wchar_t title[32]{};
                GetWindowTextW(w, title, 32);
                if (IsWindowVisible(w) && !std::wcscmp(title, L"Skate 3")) *reinterpret_cast<HWND*>(p) = w;
                return TRUE;
            }, reinterpret_cast<LPARAM>(&found));
            return found;
        };
        for (int i = 0; i < 320 && !b.came; ++i, Sleep(50)) b.came = box() != nullptr;
        b.after = GetTickCount64() - began;
        if (b.came && while_up) while_up(pi.hProcess, folder);
        else if (b.came) {
            wchar_t text[1600]{};
            GetDlgItemTextW(box(), 0xFFFF, text, static_cast<int>(std::size(text)));
            b.text = text;
            Sleep(4000); // (longer than the patience)
            b.stayed = box() != nullptr;
            PostMessageW(box(), WM_CLOSE, 0, 0);
        }
        b.ended = WaitForSingleObject(pi.hProcess, 9000) == WAIT_OBJECT_0 && all_gone(8000); // (and no second box)
        TerminateProcess(pi.hProcess, 99);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    std::error_code none;
    for (const auto& e : fs::directory_iterator(folder / "crash-reports", none)) b.windows += e.path().extension() == ".opened";
    fs::remove_all(folder.parent_path(), none);
    return b;
}

// A game that ends without a crash: what its watcher costs, how long it stays, and that it leaves nothing.
void check_no_crash(bool by_hand, bool window) {
    const std::string what = std::string(by_hand ? "ended by hand" : "a normal end") + (window ? "" : ", hidden");
    const fs::path folder = fs::temp_directory_path() / ("s3ce-crash-none-" + std::to_string(GetCurrentProcessId()));
    fs::create_directories(folder);
    std::wstring command = L"\"" + this_program().wstring() + L"\" --child exit \"" + folder.wstring() + L"\"" + (window ? L" window" : L"");
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return check(false, what);
    Sleep(1000);
    const auto watchers = copies(pi.dwProcessId);
    check(watchers.size() == (window ? 1u : 0u), what + ": watchers: " + std::to_string(watchers.size()));
    const HANDLE watcher = watchers.empty() ? nullptr : OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, watchers[0]);
    if (watcher) {
        check(copies(watchers[0]).empty(), what + ": nobody watches the watcher");
        PROCESS_MEMORY_COUNTERS_EX memory{};
        K32GetProcessMemoryInfo(watcher, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof memory);
        std::printf("the watcher: %llu KB private, %llu KB of the PC's memory\n", static_cast<unsigned long long>(memory.PrivateUsage >> 10), static_cast<unsigned long long>(memory.WorkingSetSize >> 10));
        check(memory.PrivateUsage < (4u << 20), what + ": the watcher is small");
    }
    if (by_hand) TerminateProcess(pi.hProcess, 1);
    WaitForSingleObject(pi.hProcess, 10000);
    LARGE_INTEGER from, to, second;
    QueryPerformanceCounter(&from);
    if (watcher) {
        check(WaitForSingleObject(watcher, 1000) == WAIT_OBJECT_0, what + ": the watcher goes with the game");
        QueryPerformanceCounter(&to);
        QueryPerformanceFrequency(&second);
        std::printf("the watcher was gone %.1f ms after the game (%s)\n", static_cast<double>(to.QuadPart - from.QuadPart) * 1000 / static_cast<double>(second.QuadPart), what.c_str());
        CloseHandle(watcher);
    }
    check(!fs::exists(folder / "crash-reports"), what + ": no report");
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    std::error_code none;
    fs::remove_all(folder, none);
    check(!fs::exists(folder), what + ": nothing holds a file of it");
}

int frames_of_the_crashed_thread(const std::string& report) {
    const auto from = report.find("STACK OF THE CRASHED THREAD"), to = report.find("REGISTERS");
    if (from == std::string::npos || to == std::string::npos) return -1;
    int n = 0;
    for (auto at = report.find("+0x", from); at != std::string::npos && at < to; at = report.find("+0x", at + 1)) ++n;
    return n;
}

// The parts side by side, each a copy of this program under a name of its own (copies() goes by it): one after the other they take minutes.
int run_parts(int parts) {
    const fs::path folder = fs::temp_directory_path() / ("s3ce-crash-parts-" + std::to_string(GetCurrentProcessId())), dll = "crash_report_test_plugin.dll";
    fs::create_directories(folder);
    fs::copy_file(this_program().parent_path() / dll, folder / dll);
    std::vector<HANDLE> running;
    for (int part = 1; part <= parts; ++part) {
        const fs::path exe = folder / ("crash_report_part" + std::to_string(part) + ".exe");
        fs::copy_file(this_program(), exe);
        std::wstring command = L"\"" + exe.wstring() + L"\" --part " + std::to_wstring(part);
        STARTUPINFOW si{};
        si.cb = sizeof si;
        PROCESS_INFORMATION pi{};
        if (!CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) { check(false, "part " + std::to_string(part) + " did not start"); continue; }
        CloseHandle(pi.hThread);
        running.push_back(pi.hProcess);
    }
    for (const HANDLE part : running) {
        DWORD code = 99;
        WaitForSingleObject(part, INFINITE);
        GetExitCodeProcess(part, &code);
        failures += static_cast<int>(code);
        CloseHandle(part);
    }
    std::error_code none;
    fs::remove_all(folder, none);
    std::printf(failures ? "%d failure(s)\n" : "crash report: all passed\n", failures);
    return failures ? 1 : 0;
}

} // namespace

int main(int argc, char** argv) {
    crash_report::watch(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc >= 4 && std::string(argv[1]) == "--child") return child(argv[2], argv[3], argc > 4, argc > 4 && std::string(argv[4]) == "window");
    if (argc == 3 && std::string(argv[1]) == "--crash-report") { // in the launcher's place
        const fs::path report = argv[2];
        const fs::path log = fs::path(report).replace_extension(".log");
        std::ofstream(report.parent_path() / (std::to_string(GetCurrentProcessId()) + ".opened"), std::ios::binary) << report.filename().string() << ": " << read(log);
        if (report.string().find("-old") == std::string::npos) fs::remove(log); // (what says it is on show: an older launcher does not)
        return 0;
    }
    const int part = argc == 3 && std::string(argv[1]) == "--part" ? std::atoi(argv[2]) : 0;
    if (!part) return run_parts(5);
    const std::string self = this_program().filename().string();
    struct Case { const char *way, *exception, *where; DWORD code; bool main_thread; };
    const Case cases[] = {
        {"read", "Exception: 0xC0000005 (access violation reading address 0x10)", "", 0xC0000005, true},
        {"write", "Exception: 0xC0000005 (access violation writing address 0x10)", "", 0xC0000005, true},
        {"nowhere", "Exception: 0xC0000005 (access violation running address 0x0)", "Crashed in: 0x0000000000000000 (in no loaded file)", 0xC0000005, true},
        {"stack", "Exception: 0xC00000FD (stack overflow)", "", 0xC00000FD, true},
        {"thread", "Error: the disc fell out (an error no part of the game handled)", "", 0xC0000409, false},
        {"purecall", "Error: a pure virtual function was called", "", 0xC0000409, true},
        {"argument", "Error: the C library was given a bad argument", "", 0xC0000409, true},
        {"heap", "Exception: 0xC0000005 (access violation writing address 0x10)", "", 0xC0000005, true},
        {"loader", "Exception: 0xC0000005 (access violation writing address 0x10)", "", 0xC0000005, true},
        {"two", "Exception: 0xC0000005 (access violation writing address 0x", "", 0xC0000005, true},
    };
    if (part == 1) for (const Case& c : cases) for (const bool window : {false, true}) {
        const std::string way = c.way;
        const Result r = run(way, window); // (heap, loader: the game can start no program then, its watcher does)
        char code[32];
        std::snprintf(code, sizeof code, "0x%08lX", r.code);
        check(r.code == c.code, way + ": exit code " + code);
        check(r.reports == 1, way + ": one report, not " + std::to_string(r.reports));
        check(r.logs == 0, way + ": the logs left: " + std::to_string(r.logs));
        check(r.took < 6000, way + ": the process was gone after " + std::to_string(r.took) + " ms");
        check(r.report.find(c.exception) != std::string::npos, way + ": says " + c.exception);
        check(r.report.find(c.where) != std::string::npos, way + ": says " + c.where);
        check(r.report.starts_with("SKATE 3 COMMUNITY EDITION CRASH REPORT\r\nBuild: 123456\r\nProgram made: "), way + ": the head");
        const int frames = frames_of_the_crashed_thread(r.report);
        check(frames >= 3, way + ": the crashed thread's stack, frames " + std::to_string(frames));
        check(r.report.find(self + "+0x", r.report.find("STACK OF THE CRASHED THREAD")) != std::string::npos, way + ": this program is on the stack");
        if (way != "two") check((r.report.find("Thread: ") != std::string::npos && r.report.find("(the game's main thread)") < r.report.find("STACK OF")) == c.main_thread, way + ": which thread");
        for (const char* piece : {"\r\nREGISTERS\r\n  rip ", "\r\nOTHER THREADS\r\n  thread ", "\r\nLOADED FILES", "ntdll.dll"}) check(r.report.find(piece) != std::string::npos, way + ": has " + piece);
        check(r.report.find("broke off") == std::string::npos, way + ": is whole");
        check(r.report.find(":\\") == std::string::npos, way + ": names no folder of this PC");
    }
    // What only the watcher sees: a short report, whole, with the log
    const auto outside = [&](const std::string& way, const char* exception) {
        const Result r = run(way, true);
        check(r.reports == 1 && r.logs == 0, way + ": one report: " + std::to_string(r.reports));
        check(r.report.starts_with(way == "fastfail-early" ? "SKATE 3 COMMUNITY EDITION CRASH REPORT\r\nBuild: not known yet\r\nProgram made: " : "SKATE 3 COMMUNITY EDITION CRASH REPORT\r\nBuild: 123456\r\nProgram made: ") && r.report.find("\r\nTime: ") != std::string::npos &&
              r.report.find("\r\nRunning for: 0:00:0") != std::string::npos && r.report.find("\r\nWindows: ") != std::string::npos, way + ": the head: " + r.report);
        check(r.report.find(std::string("\r\nException: ") + exception + " (seen from outside: Windows ended the game before it could write more)\r\n") != std::string::npos, way + ": says " + exception);
        check(r.report.find(":\\") == std::string::npos, way + ": names no folder of this PC");
    };
    if (part == 2) {
    outside("fastfail", "0xC0000409");
    outside("fastfail-early", "0xC0000409"); // (before it opened its log: the last session's is not taken for this run's)
    for (const char* way : {"plugin-abort", "plugin-noexcept", "plugin-fastfail"}) outside(way, "0xC0000409");
    outside("plugin-corrupt", "0xC0000374");
    // A plugin's crash with a stack says whose plugin.dll it is
    struct PluginCase { const char *way, *exception; DWORD code; bool in_plugin; };
    for (const PluginCase& c : {PluginCase{"plugin-bad", "Exception: 0xC0000005 (access violation writing address 0x10)", 0xC0000005, true},
                                PluginCase{"plugin-ownthread", "Exception: 0xC0000005 (access violation writing address 0x10)", 0xC0000005, true},
                                PluginCase{"plugin-throw", "Exception: 0xE06D7363 (C++ error nobody handled)", 0xE06D7363, false},
                                PluginCase{"plugin-filter", "Exception: 0xC0000005 (access violation writing address 0x10)", 0xC0000005, false}}) {
        const std::string way = c.way;
        const Result r = run(way, true);
        char code[32];
        std::snprintf(code, sizeof code, "0x%08lX", r.code);
        check(r.code == c.code, way + ": exit code " + code);
        check(r.reports == 1 && r.logs == 0, way + ": one report: " + std::to_string(r.reports));
        check(r.report.find(c.exception) != std::string::npos, way + ": says " + c.exception);
        check((r.report.find("\r\nCrashed in: some-pack\\plugin.dll+0x") != std::string::npos) == c.in_plugin, way + ": crashed in the pack's plugin.dll or not");
        const auto stack = r.report.find("STACK OF THE CRASHED THREAD"), end = r.report.find("REGISTERS");
        if (way != "plugin-filter") check(r.report.find("  some-pack\\plugin.dll+0x", stack) < end, way + ": the pack is on the stack");
        check(r.report.find("\r\n  some-pack\\plugin.dll  ", end) != std::string::npos && r.report.find("  mod\\") == std::string::npos, way + ": the pack is among the loaded files");
        check(r.report.find(":\\") == std::string::npos, way + ": names no folder of this PC");
    }
    const Result dllmain = run("plugin-dllmain", true); // (Windows catches it: the plugin is not loaded, and the game goes on)
    check(dllmain.code == 0 && !dllmain.reports, "plugin-dllmain: the game goes on");
    }
    // A game that stopped answering: its report is there while it hangs, and stays only when the game ends like that
    for (const auto& [way, killed, kept] : {std::tuple{"freeze-killed", 1, true}, {"freeze-killed", 2, true}, {"freeze-watchdog", -1, false}, {"freeze-back", -1, false}, {"freeze-closing", -1, false}}) {
        if (part != (kept || !std::strcmp(way, "freeze-watchdog") ? 3 : 4)) continue;
        const Result r = run(way, true, killed);
        const std::string what = std::string(way) + " (" + std::to_string(r.code) + ")", &text = r.while_frozen;
        check(r.reports == (kept ? 1 : 0) && r.windows == r.reports && r.logs == 0, what + ": reports left " + std::to_string(r.reports) + ", windows " + std::to_string(r.windows));
        check(text.starts_with("SKATE 3 COMMUNITY EDITION CRASH REPORT\r\nBuild: 123456\r\n") && text.find("\r\nError: the game stopped answering\r\n") != std::string::npos, what + ": says so");
        check(text.find("Exception: ") == std::string::npos && text.find("\r\nTHREADS\r\n  thread ") != std::string::npos && text.find("\r\nLOADED FILES") != std::string::npos, what + ": the threads, no exception");
        const auto first = text.find("THREADS\r\n");
        check(text.find("(the game's main thread)\r\n     0  ntdll.dll+0x") < text.find("\r\n", first + 9) + 20 && text.find(self + "+0x", first) < text.find("  thread ", first + 20), what + ": the main thread first, with its stack");
        check(text.find(":\\") == std::string::npos, what + ": names no folder of this PC");
        if (kept) check(r.report == text, what + ": the report is the one of the freeze");
    }
    if (part == 4) {
    const Result froze_then_crashed = run("freeze-crash", true);
    check(froze_then_crashed.reports == 1 && froze_then_crashed.report.find("STACK OF THE CRASHED THREAD") != std::string::npos, "freeze-crash: one report, the crash's: " + std::to_string(froze_then_crashed.reports));
    check(run("freeze-killed", false, 1).while_frozen.empty(), "freeze, hidden: no report");
    }
    if (part == 5) {
    for (const bool window : {true, false}) for (const bool by_hand : {false, true}) check_no_crash(by_hand, window);
    const Result closed = run("error", true);
    check(closed.code == 7, "closed with an error: the window came up");
    check(closed.report.find("Error: Vulkan: out of memory  Close other games.") != std::string::npos, "closed with an error: the reason on one line");
    check(closed.report.find("STACK OF") == std::string::npos && closed.report.find("LOADED FILES") != std::string::npos, "closed with an error: no stack, the files");
    check(run("error-old", true).code == 8, "closed with an error, an older launcher: the game tells the player itself");
    // no launcher.exe: the game's own message box, on a thread that did not crash, for as long as the player wants; the watcher's where the game can open none
    for (const char* way : {"read", "stack", "two", "loader", "fastfail"}) {
        const Box b = run_with_box(way);
        check(b.came, std::string(way) + ", no launcher: the message box came");
        check(b.stayed, std::string(way) + ", no launcher: it stays until it is closed");
        check(b.ended, std::string(way) + ", no launcher: the process is gone after that");
    }
    // Ended with its box still up, the game has told nobody: its watcher does, unless the launcher that started it has shown the report
    const auto with_launcher = [](HANDLE game, const fs::path& folder) { fs::copy_file(this_program(), folder / "launcher.exe"); TerminateProcess(game, 0xC0000005); };
    const auto shown = [](HANDLE game, const fs::path& folder) {
        fs::copy_file(this_program(), folder / "launcher.exe");
        TerminateProcess(game, 0xC0000005);
        for (const auto& e : fs::directory_iterator(folder / "crash-reports")) if (e.path().extension() == ".log") fs::remove(e.path());
    };
    check(run_with_box("read", false, with_launcher).windows == 1, "ended with the box up: the watcher starts the launcher");
    check(run_with_box("read", false, shown).windows == 0, "ended with the box up, shown already: no second window");
    // An older launcher.exe takes no notice of a report: the box after the patience
    for (const char* way : {"read-old", "fastfail-old"}) {
        const Box b = run_with_box(way, true);
        check(b.came && b.after > 2900 && b.windows == 1 && b.ended && b.text.starts_with(L"Skate 3 crashed. The report is here:\n"), std::string(way) + ": the box after " + std::to_string(b.after) + " ms");
    }
    // No report could be written: the reason, and no path
    for (const char* way : {"read-nofolder", "fastfail-nofolder"}) {
        const Box b = run_with_box(way, true);
        check(b.came && b.ended && b.text.starts_with(L"Skate 3 crashed. Its report could not be written:\n") && b.text.size() > 60 && b.text.find(L'\\') == std::wstring::npos, std::string(way) + ": the box says why");
    }
    }
    return failures;
}
#endif
