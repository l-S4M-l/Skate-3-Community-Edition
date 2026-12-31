// ==== crash report ==== (crash_report.hpp) The thread that crashed writes the report itself: a lock it holds (the heap's, the loader's) is open
// to it and to no other thread. A spare one, made at the start, writes when the stack has run out, and otherwise ends the process if the
// writing never does. Fixed buffers, and first what a report cannot do without: the heap may be broken.
// What Windows ends at once never comes here (__fastfail, a damaged heap, a plugin that gives up): the watcher, a second start of this same exe
// that only waits for the game to end, writes a short report then, and opens the window where the game could not. A game that stopped answering
// writes a report while it hangs (watch_for_freeze); the watcher shows it when the player, or anything else, ends the game like that.
#include "crash_report.hpp"

#include "skate3/io/long_path.hpp"

#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <csignal>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <exception>
#include <iterator>
#include <system_error>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "version.lib")

namespace {

constexpr int kCrashFrames = 128, kThreadFrames = 40, kModules = 512, kThreads = 256;
constexpr DWORD kWait = 10000;
constexpr char kWatch[] = "--crash-watch";
// launcher/tests/test_real_crash.py: a hidden run that reports as a played one does, and no message box (Windows plays a sound with each)
bool test_run() { return GetEnvironmentVariableW(L"SKATE3_TEST_CRASH", nullptr, 0) != 0; }
enum Stage : LONG { kNothing, kFacts, kWhole, kStarted, kTold }; // how far a crash's report came; kStarted: the launcher is to show it

struct Module {
    std::uintptr_t base = 0;
    DWORD size = 0;
    char name[224]{};
};

struct Shared { // what the watcher knows of the game: memory of both
    wchar_t folder[1024]{}, log[1024]{}, launcher[1024]{}, report[1200]{}, log_copy[1200]{};
    wchar_t frozen_report[1200]{}, frozen_log[1200]{};
    char build[64] = "not known yet";
    ULONGLONG started = 0, began = 0; // began: when this run did, as a file's time
    DWORD patience = 0;
    volatile LONG stage = kNothing, frozen = 0, over = 0; // frozen: the game does not answer, and there is a report of it; over: ended
} own;

struct State {
    Shared* s = &own;
    char reason[2048]{};
    bool window = true;
    DWORD main_thread = 0, crashed_thread = 0, spare_id = 0, freeze_id = 0, freeze = 0, error = 0; // error: why the report could not be written
    HANDLE spare = nullptr, ready = nullptr, wake = nullptr, on_disk = nullptr, written = nullptr;
    LONG(NTAPI* end_process)(HANDLE, LONG) = nullptr;
    volatile LONG taken = 0, writing_freeze = 0;
    EXCEPTION_POINTERS* crash = nullptr; // none: closed_with_error
    LPTOP_LEVEL_EXCEPTION_FILTER filter = nullptr; // the game's own (set_filter)
    HANDLE file = INVALID_HANDLE_VALUE;
    bool started_window = false, box = false;
    Module modules[kModules]{};
    int module_count = 0;
    char line[4096]{};
} g;

void out(const char* format, ...) {
    if (g.taken && GetCurrentThreadId() == g.freeze_id) return; // (a crash is written now, in the same buffers)
    va_list values;
    va_start(values, format);
    const int n = std::vsnprintf(g.line, sizeof g.line - 2, format, values);
    va_end(values);
    if (n < 0) return;
    std::size_t length = std::min<std::size_t>(static_cast<std::size_t>(n), sizeof g.line - 3);
    g.line[length++] = '\r';
    g.line[length++] = '\n';
    DWORD done = 0;
    if (!WriteFile(g.file, g.line, static_cast<DWORD>(length), &done, nullptr) && !g.error) g.error = GetLastError();
}

// One part of a report. With the heap broken or gone the parts that need it fail, and each costs only itself: the stack is worth most.
template <class Print> void part(Print print) {
    __try {
        print();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out("(a part is missing here: 0x%08lX)", GetExceptionCode());
    }
}

const char* code_name(DWORD code) {
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "access violation";
    case EXCEPTION_IN_PAGE_ERROR: return "a file could not be read (in-page error)";
    case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
    case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "division by zero";
    case EXCEPTION_BREAKPOINT: return "breakpoint";
    case EXCEPTION_DATATYPE_MISALIGNMENT: return "misaligned data";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "array bounds exceeded";
    case 0xC0000374: return "heap corruption";
    case 0xC0000409: return "the program ended itself";
    case 0xC06D007E: return "a DLL was not found";
    case 0xC06D007F: return "a function was not found in a DLL";
    case 0xE06D7363: return "C++ error nobody handled";
    default: return "unknown";
    }
}

// The file's name alone: its folder can hold the player's name. But every plugin's file is called plugin.dll (<pack>\mod\plugin.dll:
// plugin_host.cpp), so of those the pack's folder is named too.
void name_module(HMODULE module, char (&name)[224]) {
    static wchar_t path[1024];
    wchar_t shown[72];
    constexpr wchar_t plugin[] = L"\\mod\\plugin.dll";
    const DWORD length = K32GetModuleFileNameExW(GetCurrentProcess(), module, path, static_cast<DWORD>(std::size(path)));
    const bool is_plugin = length >= std::size(plugin) && !_wcsicmp(path + length - (std::size(plugin) - 1), plugin);
    if (is_plugin) path[length - (std::size(plugin) - 1)] = 0;
    const wchar_t* last = std::wcsrchr(path, L'\\');
    _snwprintf_s(shown, _TRUNCATE, L"%.60s%s", last ? last + 1 : path, is_plugin ? L"\\plugin.dll" : L"");
    WideCharToMultiByte(CP_UTF8, 0, shown, -1, name, sizeof name, nullptr, nullptr);
}

void read_modules() {
    static HMODULE handles[kModules];
    DWORD bytes = 0;
    g.module_count = 0;
    if (!K32EnumProcessModules(GetCurrentProcess(), handles, sizeof handles, &bytes)) return;
    const int count = static_cast<int>(std::min<std::size_t>(bytes / sizeof(HMODULE), kModules));
    for (int i = 0; i < count; ++i) {
        MODULEINFO info{};
        Module& m = g.modules[g.module_count];
        if (!K32GetModuleInformation(GetCurrentProcess(), handles[i], &info, sizeof info)) continue;
        m.base = reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
        m.size = info.SizeOfImage;
        name_module(handles[i], m.name);
        ++g.module_count;
    }
}

// "igvk64.dll+0x5CFAB2", "some-pack\plugin.dll+0x1A40"
const char* place(std::uintptr_t at) {
    static char text[256];
    for (int i = 0; i < g.module_count; ++i)
        if (at >= g.modules[i].base && at - g.modules[i].base < g.modules[i].size) {
            std::snprintf(text, sizeof text, "%s+0x%llX", g.modules[i].name, static_cast<unsigned long long>(at - g.modules[i].base));
            return text;
        }
    std::snprintf(text, sizeof text, "0x%016llX (in no loaded file)", static_cast<unsigned long long>(at));
    return text;
}

int walk(CONTEXT c, std::uintptr_t* frames, int most) {
    int n = 0;
    __try {
        for (;;) {
            frames[n++] = c.Rip;
            if (n == most) break;
            DWORD64 base = 0;
            if (PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr)) {
                void* handler = nullptr;
                DWORD64 frame = 0;
                RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &handler, &frame, nullptr);
            } else { // a function without a frame of its own, or a call into nowhere: the return address is on top
                c.Rip = *reinterpret_cast<const DWORD64*>(c.Rsp);
                c.Rsp += 8;
            }
            if (!c.Rip) break;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return n;
}

void print_stack(const CONTEXT& context, int most) {
    static std::uintptr_t frames[kCrashFrames];
    const int n = walk(context, frames, most);
    for (int i = 0; i < n; ++i) out("  %2d  %s", i, place(frames[i]));
}

// What the driver compiles right now: the note shader_safe_mode.hpp keeps for as long as a compile runs
// shortcut: a relative name, so with the game in a folder of over 200 letters this line is missing; make it long in install if one is ever missed
void print_running_compile() {
    char path[80], text[256];
    std::snprintf(path, sizeof path, "local\\cache\\shader-compile-running-%lu.txt", GetCurrentProcessId());
    const HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD got = 0;
    ReadFile(file, text, sizeof text - 1, &got, nullptr);
    CloseHandle(file);
    text[got] = 0;
    text[std::strcspn(text, "\r\n")] = 0;
    out("Shader compile running: %s", text);
}

void print_head(const SYSTEMTIME& local) {
    SYSTEMTIME utc;
    GetSystemTime(&utc);
    out("SKATE 3 COMMUNITY EDITION CRASH REPORT");
    out("Build: %s", g.s->build);
    const auto base = reinterpret_cast<const char*>(GetModuleHandleW(nullptr)); // (the same number is in the build's .map: tools/crash_names.py)
    out("Program made: %08lX", reinterpret_cast<const IMAGE_NT_HEADERS*>(base + reinterpret_cast<const IMAGE_DOS_HEADER*>(base)->e_lfanew)->FileHeader.TimeDateStamp);
    out("Time: %04u-%02u-%02u %02u:%02u:%02u.%03u (UTC %04u-%02u-%02u %02u:%02u:%02u)", local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute,
        local.wSecond, local.wMilliseconds, utc.wYear, utc.wMonth, utc.wDay, utc.wHour, utc.wMinute, utc.wSecond);
    const ULONGLONG ran = (GetTickCount64() - g.s->started) / 1000;
    out("Running for: %llu:%02llu:%02llu", ran / 3600, ran / 60 % 60, ran % 60);
}

void print_windows() {
    OSVERSIONINFOW windows{};
    windows.dwOSVersionInfoSize = sizeof windows;
    if (const auto version = reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion")); version && version(&windows) == 0)
        out("Windows: %lu.%lu.%lu", windows.dwMajorVersion, windows.dwMinorVersion, windows.dwBuildNumber);
}

void print_facts(const SYSTEMTIME& local, const char* reason) {
    print_head(local);
    if (!g.window) out("Hidden run: yes");
    if (g.crash) {
        const EXCEPTION_RECORD& e = *g.crash->ExceptionRecord;
        if ((e.ExceptionCode == EXCEPTION_ACCESS_VIOLATION || e.ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && e.NumberParameters >= 2) {
            const auto how = e.ExceptionInformation[0];
            out("Exception: 0x%08lX (%s %s address 0x%llX)", e.ExceptionCode, code_name(e.ExceptionCode), how == 0 ? "reading" : how == 1 ? "writing" : "running",
                static_cast<unsigned long long>(e.ExceptionInformation[1]));
            if (e.ExceptionCode == EXCEPTION_IN_PAGE_ERROR && e.NumberParameters >= 3) out("Disk error: 0x%08llX", static_cast<unsigned long long>(e.ExceptionInformation[2]));
        } else out("Exception: 0x%08lX (%s)", e.ExceptionCode, code_name(e.ExceptionCode));
        out("Crashed in: %s", place(reinterpret_cast<std::uintptr_t>(e.ExceptionAddress)));
        out("Thread: %lu%s", g.crashed_thread, g.crashed_thread == g.main_thread ? " (the game's main thread)" : "");
    }
    if (*reason) out("Error: %s", reason);
}

void print_memory() {
    PROCESS_MEMORY_COUNTERS_EX process{};
    MEMORYSTATUSEX pc{};
    pc.dwLength = sizeof pc;
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&process), sizeof process) && GlobalMemoryStatusEx(&pc))
        out("Memory: the game used %llu MB (%llu MB reserved); the PC had %llu of %llu MB free, %llu MB left to give out",
            static_cast<unsigned long long>(process.WorkingSetSize >> 20), static_cast<unsigned long long>(process.PrivateUsage >> 20),
            static_cast<unsigned long long>(pc.ullAvailPhys >> 20), static_cast<unsigned long long>(pc.ullTotalPhys >> 20), static_cast<unsigned long long>(pc.ullAvailPageFile >> 20));
}

void print_registers(const CONTEXT& c) {
    out("");
    out("REGISTERS");
    out("  rip %016llX  rsp %016llX  rbp %016llX  flags %08lX", c.Rip, c.Rsp, c.Rbp, c.EFlags);
    out("  rax %016llX  rbx %016llX  rcx %016llX  rdx %016llX", c.Rax, c.Rbx, c.Rcx, c.Rdx);
    out("  rsi %016llX  rdi %016llX  r8  %016llX  r9  %016llX", c.Rsi, c.Rdi, c.R8, c.R9);
    out("  r10 %016llX  r11 %016llX  r12 %016llX  r13 %016llX", c.R10, c.R11, c.R12, c.R13);
    out("  r14 %016llX  r15 %016llX", c.R14, c.R15);
}

void read_version(HMODULE file, char (&version)[48]) {
    static char data[16384];
    static wchar_t path[1024];
    VS_FIXEDFILEINFO* info = nullptr;
    UINT size = 0;
    __try {
        if (K32GetModuleFileNameExW(GetCurrentProcess(), file, path, static_cast<DWORD>(std::size(path))) &&
            GetFileVersionInfoW(path, 0, sizeof data, data) && VerQueryValueW(data, L"\\", reinterpret_cast<void**>(&info), &size) && info)
            std::snprintf(version, sizeof version, "%u.%u.%u.%u", HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS), HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
    } __except (EXCEPTION_EXECUTE_HANDLER) { // (the file's line stays, without its version)
    }
}

void print_versions() {
    out("");
    out("LOADED FILES (name, version, address, size)");
    for (int i = 0; i < g.module_count; ++i) {
        const Module& m = g.modules[i];
        char version[48] = "-";
        read_version(reinterpret_cast<HMODULE>(m.base), version);
        out("  %-40s %-20s %016llX %8lX", m.name, version, static_cast<unsigned long long>(m.base), m.size);
    }
}

void print_thread(DWORD id) {
    const HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT, FALSE, id);
    if (!thread) return;
    static CONTEXT c;
    static std::uintptr_t frames[kThreadFrames];
    c.ContextFlags = CONTEXT_FULL;
    int n = 0;
    // (nothing is written while it stands still: it may hold a lock that writing needs)
    if (SuspendThread(thread) != static_cast<DWORD>(-1)) {
        if (GetThreadContext(thread, &c)) n = walk(c, frames, kThreadFrames);
        ResumeThread(thread);
    }
    CloseHandle(thread);
    out("  thread %lu%s", id, id == g.main_thread ? " (the game's main thread)" : "");
    for (int i = 0; i < n; ++i) out("    %2d  %s", i, place(frames[i]));
}

// All but `first`, whose stack is in the report already, and this one
void print_threads(DWORD first) {
    const HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (list == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 t{};
    t.dwSize = sizeof t;
    int shown = 0;
    for (BOOL more = Thread32First(list, &t); more && shown < kThreads; more = Thread32Next(list, &t)) {
        if (t.th32OwnerProcessID != GetCurrentProcessId() || t.th32ThreadID == first || t.th32ThreadID == GetCurrentThreadId()) continue;
        print_thread(t.th32ThreadID);
        ++shown;
    }
    CloseHandle(list);
}

void print_report(const SYSTEMTIME& local, const char* reason, volatile LONG& facts, bool freeze) {
    part(read_modules);
    part([&] { print_facts(local, reason); });
    facts = 1; // (kFacts, or frozen: from here on the file is worth showing)
    part(print_running_compile);
    part(print_memory);
    part(print_windows);
    if (freeze) {
        out("");
        out("THREADS");
        part([] { print_thread(g.main_thread); });
        part([] { print_threads(g.main_thread); });
    } else if (g.crash) {
        out("");
        out("STACK OF THE CRASHED THREAD (newest first)");
        part([] { print_stack(*g.crash->ContextRecord, kCrashFrames); });
        print_registers(*g.crash->ContextRecord);
        out("");
        out("OTHER THREADS");
        part([] { print_threads(g.crashed_thread); });
    }
    part(print_versions);
}

// The report's path as the player and the launcher know it (skate3::io::plain_path, without the heap)
const wchar_t* plain_report() {
    static wchar_t share[1200];
    const wchar_t* const path = g.s->report;
    if (!std::wcsncmp(path, L"\\\\?\\UNC\\", 8)) return _snwprintf_s(share, _TRUNCATE, L"\\\\%s", path + 8), share;
    return std::wcsncmp(path, L"\\\\?\\", 4) ? path : path + 4;
}

void open_window() {
    static wchar_t command[2400];
    _snwprintf_s(command, _TRUNCATE, L"\"%s\" --crash-report \"%s\"", g.s->launcher, plain_report());
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (GetFileAttributesW(g.s->launcher) != INVALID_FILE_ATTRIBUTES && CreateProcessW(g.s->launcher, command, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        AllowSetForegroundWindow(pi.dwProcessId);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        g.started_window = true;
        g.s->stage = kStarted;
    }
}

void message_box() {
    static wchar_t text[1600], why[400];
    if (test_run()) { // (only a note that there would be one)
        _snwprintf_s(text, _TRUNCATE, L"%s.box", g.s->report);
        if (const HANDLE note = CreateFileW(text, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr); note != INVALID_HANDLE_VALUE) CloseHandle(note);
        g.s->stage = kTold;
        return;
    }
    if (g.error) {
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, g.error, 0, why, static_cast<DWORD>(std::size(why)), nullptr);
        _snwprintf_s(text, _TRUNCATE, L"Skate 3 crashed. Its report could not be written:\n%s", why);
    } else _snwprintf_s(text, _TRUNCATE, L"Skate 3 crashed. The report is here:\n%s", plain_report());
    if (MessageBoxW(nullptr, text, L"Skate 3", MB_OK | MB_ICONERROR | MB_SETFOREGROUND)) g.s->stage = kTold;
}

// (CopyFile loads a library, which a crash inside the loader makes impossible)
void copy_log(const wchar_t* copy) {
    static char part[65536];
    const HANDLE from = CreateFileW(g.s->log, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    const HANDLE to = CreateFileW(copy, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD got = 0, put = 0;
    ULARGE_INTEGER changed{}; // (a game that ended before it opened its log: the last session's is there, and is not copied)
    if (FILETIME t; from != INVALID_HANDLE_VALUE && GetFileTime(from, nullptr, nullptr, &t)) changed = {t.dwLowDateTime, t.dwHighDateTime};
    while (changed.QuadPart >= g.s->began && from != INVALID_HANDLE_VALUE && to != INVALID_HANDLE_VALUE && ReadFile(from, part, sizeof part, &got, nullptr) && got) WriteFile(to, part, got, &put, nullptr);
    if (from != INVALID_HANDLE_VALUE) CloseHandle(from);
    if (to != INVALID_HANDLE_VALUE) CloseHandle(to);
}

void name_files(const SYSTEMTIME& local, wchar_t (&report)[1200], wchar_t (&log_copy)[1200]) {
    CreateDirectoryW(g.s->folder, nullptr);
    wchar_t name[80];
    _snwprintf_s(name, _TRUNCATE, L"\\crash-%04u-%02u-%02u_%02u-%02u-%02u", local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute, local.wSecond);
    _snwprintf_s(report, _TRUNCATE, L"%s%s.txt", g.s->folder, name);
    _snwprintf_s(log_copy, _TRUNCATE, L"%s%s.log", g.s->folder, name);
}

void write_all() {
    SYSTEMTIME local;
    GetLocalTime(&local);
    name_files(local, g.s->report, g.s->log_copy);
    // The log first: a report that gets stuck costs the rest of itself, not the log. (Nobody joins a hidden run's files, and its log can be
    // the visible game's: names, chat.)
    if (g.window) copy_log(g.s->log_copy);
    g.file = CreateFileW(g.s->report, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g.file == INVALID_HANDLE_VALUE) g.error = GetLastError();
    else {
        print_report(local, g.reason, g.s->stage, false);
        CloseHandle(g.file);
        g.s->stage = kWhole;
    }
    SetEvent(g.on_disk);
    if (!g.window) return;
    if (!g.error) open_window();
    g.box = g.crash && !g.started_window;
    if (!g.crash) g.s->stage = kTold; // (an error the game could name has a message box of its own: closed_with_error)
}

void write_guarded() {
    __try {
        write_all();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    SetEvent(g.written);
}

void write_freeze() {
    SYSTEMTIME local;
    GetLocalTime(&local);
    name_files(local, g.s->frozen_report, g.s->frozen_log);
    copy_log(g.s->frozen_log);
    const HANDLE file = CreateFileW(g.s->frozen_report, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE || g.taken) return;
    g.file = file;
    print_report(local, "the game stopped answering", g.s->frozen, true);
    CloseHandle(file);
    if (!g.taken) g.error = 0; // (a crash's own report may do better)
}

void drop_freeze() {
    DeleteFileW(g.s->frozen_report);
    DeleteFileW(g.s->frozen_log);
}

// Windows knows whether the game's main thread answers: IsHungAppWindow says so when the thread has not looked for its windows' messages for
// 5 s, and asks the game itself nothing. Counted in looks, one a second: the PC's sleep or a debugger's stop is no more than one. (Once its
// window is closed the game saves and ends behind it, and its watchdog ends it after 30 s, game_closing.hpp: the report is there before.)
DWORD WINAPI watch_for_freeze(void*) {
    struct Windows { HWND one; bool visible; };
    bool begun = false, written = false; // (begun: before the first window nothing can have stopped)
    for (DWORD stuck = 0; WaitForSingleObject(g.wake, 1000) == WAIT_TIMEOUT && !g.s->over;) {
        Windows w{};
        EnumThreadWindows(g.main_thread, [](HWND h, LPARAM p) -> BOOL {
            auto& found = *reinterpret_cast<Windows*>(p);
            found.one = h;
            found.visible = IsWindowVisible(h);
            return !found.visible;
        }, reinterpret_cast<LPARAM>(&w));
        begun = begun || w.visible;
        if (!begun || (w.one && !IsHungAppWindow(w.one))) {
            if (written) g.s->frozen = 0, drop_freeze();
            written = false;
            stuck = 0;
        } else if (stuck += 1000; !written && stuck >= g.freeze) {
            written = true;
            g.writing_freeze = 1;
            write_freeze();
            g.writing_freeze = 0;
        }
    }
    return 0;
}

bool stack_ran_out() { return g.crash && g.crash->ExceptionRecord->ExceptionCode == EXCEPTION_STACK_OVERFLOW; }

DWORD WINAPI spare(void*) {
    SetEvent(g.ready);
    WaitForSingleObject(g.wake, INFINITE);
    if (!g.crash) return 0; // (closed_with_error: a healthy game, which waits by itself)
    // Windows cannot start a program for a thread that holds the heap's or the loader's lock, nor end the process the usual way. The report is
    // written by then, and the launcher that started the game shows it when the game is gone (gui/main_window.py _game_crashed), or the watcher.
    // (A start can also take long by itself, while a virus scanner reads the launcher.)
    const HANDLE done[] = {g.on_disk, g.written};
    if (stack_ran_out()) write_guarded();
    else if (WaitForMultipleObjects(2, done, FALSE, kWait) == WAIT_TIMEOUT || WaitForSingleObject(g.written, g.s->patience) != WAIT_OBJECT_0)
        g.end_process(GetCurrentProcess(), static_cast<LONG>(g.crash->ExceptionRecord->ExceptionCode));
    if (g.box) message_box(); // on this thread: on the crashed one the game's own window would go on working under it
    return 0;
}

// Until the player has read the message box. One that does not come up within the patience (the loader's lock is held) never will.
void wait_for_the_box() {
    const auto up = [] {
        bool found = false;
        EnumThreadWindows(g.spare_id, [](HWND w, LPARAM p) -> BOOL { if (IsWindowVisible(w)) *reinterpret_cast<bool*>(p) = true; return TRUE; }, reinterpret_cast<LPARAM>(&found));
        return found;
    };
    for (DWORD waited = 0; g.box && waited < g.s->patience; waited += 100) {
        if (WaitForSingleObject(g.spare, 100) == WAIT_OBJECT_0) return;
        if (up()) return WaitForSingleObject(g.spare, INFINITE), void();
    }
}

void report(EXCEPTION_POINTERS* crash) noexcept {
    if (!g.spare) return;
    if (InterlockedExchange(&g.taken, 1)) { // another thread's crash is being written: the process stays until that is done
        if (GetCurrentThreadId() != g.crashed_thread && WaitForSingleObject(g.written, kWait + g.s->patience) == WAIT_OBJECT_0) wait_for_the_box();
        return;
    }
    g.crash = crash;
    g.crashed_thread = GetCurrentThreadId();
    SetEvent(g.wake);
    for (int i = 0; g.writing_freeze && i < 20; ++i) Sleep(100); // (it writes no more: out)
    if (stack_ran_out()) WaitForSingleObject(g.written, kWait + g.s->patience);
    else write_guarded();
    wait_for_the_box();
}

// What ends the process without an exception Windows shows to a filter: abort() (an error no thread caught, too), a pure virtual call, a
// bad argument to the C library. As the crash it is, with the exit code it had without this.
[[noreturn]] void fatal(const char* what) noexcept {
    if (!*g.reason) std::snprintf(g.reason, sizeof g.reason, "%s", what);
    static CONTEXT context;
    static EXCEPTION_RECORD record;
    static EXCEPTION_POINTERS pointers{&record, &context};
    RtlCaptureContext(&context);
    record.ExceptionCode = 0xC0000409;
    record.ExceptionAddress = reinterpret_cast<void*>(context.Rip);
    g.filter(&pointers); // (the game's own, which writes to the log first)
    TerminateProcess(GetCurrentProcess(), 0xC0000409);
    std::abort();
}

void on_abort(int) {
    try {
        if (const auto error = std::current_exception()) std::rethrow_exception(error);
    } catch (const std::exception& e) {
        std::snprintf(g.reason, sizeof g.reason, "%s (an error no part of the game handled)", e.what());
    } catch (...) {
    }
    fatal("the game gave up (abort)");
}

// The watcher gets two handles and nothing else of the game's (its log would stay taken): the process to wait for, and the memory
// with what to write.
void start_watcher() {
    static wchar_t exe[1024], command[1200];
    const HANDLE self = GetCurrentProcess();
    SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
    HANDLE handles[2] = {nullptr, CreateFileMappingW(INVALID_HANDLE_VALUE, &inherit, PAGE_READWRITE, 0, sizeof(Shared), nullptr)};
    const auto shared = handles[1] ? static_cast<Shared*>(MapViewOfFile(handles[1], FILE_MAP_WRITE, 0, 0, 0)) : nullptr;
    const DWORD length = GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
    alignas(16) static char list_memory[256];
    const auto list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(list_memory);
    SIZE_T list_size = sizeof list_memory;
    if (shared && length && length < std::size(exe) && DuplicateHandle(self, self, self, &handles[0], SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, TRUE, 0) &&
        InitializeProcThreadAttributeList(list, 1, 0, &list_size) &&
        UpdateProcThreadAttribute(list, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof handles, nullptr, nullptr)) {
        *shared = own;
        g.s = shared;
        STARTUPINFOEXW si{};
        si.StartupInfo.cb = sizeof si;
        si.StartupInfo.dwFlags = STARTF_FORCEOFFFEEDBACK; // (no busy mouse pointer for a program that never opens a window)
        si.lpAttributeList = list;
        PROCESS_INFORMATION pi{};
        for (const DWORD job : {DWORD{CREATE_BREAKAWAY_FROM_JOB}, DWORD{0}}) { // (out of a job that would end it with the game, where the job lets it)
            _snwprintf_s(command, _TRUNCATE, L"\"%s\" %hs %llx %llx", exe, kWatch, reinterpret_cast<unsigned long long>(handles[0]), reinterpret_cast<unsigned long long>(handles[1]));
            if (!CreateProcessW(exe, command, nullptr, nullptr, TRUE, job | EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW, nullptr, nullptr, &si.StartupInfo, &pi)) continue;
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            break;
        }
    }
    for (const HANDLE h : handles)
        if (h) CloseHandle(h);
}

// (the same rule as launcher/backend/crash_report.py is_crash: closing by force, Ctrl+C and signing out are none)
bool is_crash(DWORD code) { return code >= 0x80000000 && code != 0xC000013A && code != 0xC0000142; }

// The launcher takes the log's copy away when it shows a report.
bool shown_within(DWORD ms) {
    for (;; ms -= 100, Sleep(100)) {
        if (GetFileAttributesW(g.s->log_copy) == INVALID_FILE_ATTRIBUTES) return true;
        if (ms < 100) return false;
    }
}

// In the watcher, the game being gone.
void finish_for_the_game(DWORD code) {
    static wchar_t part[1210];
    // (ended by Task Manager or Windows while it did not answer. Code 0 is its own close watchdog: the player had closed it, during a slow load say)
    const bool froze = code && g.s->frozen && !g.s->over && g.s->stage == kNothing;
    if (!froze && *g.s->frozen_report) drop_freeze();
    if (froze) {
        wcscpy_s(g.s->report, g.s->frozen_report);
        wcscpy_s(g.s->log_copy, g.s->frozen_log);
    } else if (!is_crash(code) || g.s->stage == kTold) return;
    else if (g.s->stage == kNothing) {
        SYSTEMTIME local;
        GetLocalTime(&local);
        if (!*g.s->report) name_files(local, g.s->report, g.s->log_copy);
        copy_log(g.s->log_copy);
        // (under its own name only when it is whole and the log is there: the launcher looks for it now)
        _snwprintf_s(part, _TRUNCATE, L"%s.part", g.s->report);
        g.file = CreateFileW(part, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g.file == INVALID_HANDLE_VALUE) g.error = GetLastError();
        else {
            print_head(local);
            out("Exception: 0x%08lX (seen from outside: Windows ended the game before it could write more)", code);
            print_windows();
            CloseHandle(g.file);
            if (!MoveFileExW(part, g.s->report, MOVEFILE_REPLACE_EXISTING) && !g.error) g.error = GetLastError();
        }
    } else {
        if (g.s->stage == kFacts) {
            g.file = CreateFileW(g.s->report, FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            out("(the report broke off here: the game was gone, 0x%08lX)", code);
            CloseHandle(g.file);
        }
        if (g.s->stage < kStarted && shown_within(3000)) return; // (the launcher that started the game sees it end too)
    }
    if (g.s->stage < kStarted && !g.error) open_window();
    if (g.s->stage == kStarted && shown_within(4 * g.s->patience)) return; // (longer than the game itself waits: nobody waits for this)
    message_box(); // (no launcher, or an older one that knows no crash reports)
}

} // namespace

namespace crash_report {

void watch(int argc, char** argv) {
    if (argc != 4 || std::strcmp(argv[1], kWatch)) return;
    const auto handle = [&](int i) { return reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(std::strtoull(argv[i], nullptr, 16))); };
    g.s = static_cast<Shared*>(MapViewOfFile(handle(3), FILE_MAP_WRITE, 0, 0, sizeof(Shared)));
    SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1)); // (its memory is the game's to use)
    DWORD code = 0;
    if (g.s && WaitForSingleObject(handle(2), INFINITE) == WAIT_OBJECT_0 && GetExitCodeProcess(handle(2), &code)) finish_for_the_game(code);
    TerminateProcess(GetCurrentProcess(), 0); // (at once: an update replaces this exe as soon as the game is gone)
}

void install(const Setup& setup) {
    if (g.spare) return;
    wcsncpy_s(own.folder, skate3::io::long_path(setup.folder).c_str(), _TRUNCATE); // (here: it needs the heap, which a crash may not have)
    wcsncpy_s(own.log, skate3::io::long_path(setup.log).c_str(), _TRUNCATE);
    wcsncpy_s(own.launcher, setup.launcher.c_str(), _TRUNCATE);
    g.window = setup.window || test_run();
    own.patience = setup.patience_ms;
    g.freeze = setup.freeze_ms;
    SetEnvironmentVariableW(L"PYINSTALLER_RESET_ENVIRONMENT", L"1"); // (the launcher unpacks its own files, not those of the one that started this game)
    g.main_thread = GetCurrentThreadId();
    own.started = GetTickCount64();
    if (FILETIME made, none; GetProcessTimes(GetCurrentProcess(), &made, &none, &none, &none))
        own.began = ULARGE_INTEGER{made.dwLowDateTime, made.dwHighDateTime}.QuadPart - 20000000; // (2 s: some drives keep a file's time no finer)
    g.wake = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g.ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g.on_disk = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g.written = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g.end_process = reinterpret_cast<LONG(NTAPI*)(HANDLE, LONG)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtTerminateProcess"));
    if (!g.ready || !g.wake || !g.on_disk || !g.written || !g.end_process) return;
    g.spare = CreateThread(nullptr, 0, spare, nullptr, 0, &g.spare_id);
    if (g.spare) WaitForSingleObject(g.ready, 2000); // (Windows starts a thread with the heap's and the loader's lock: not once a crash holds them)
    if (g.window) {
        start_watcher();
        if (const HANDLE thread = CreateThread(nullptr, 0, watch_for_freeze, nullptr, 0, &g.freeze_id)) CloseHandle(thread);
    }
    set_filter([](EXCEPTION_POINTERS* crash) -> LONG {
        write(crash);
        return EXCEPTION_CONTINUE_SEARCH;
    });
    std::signal(SIGABRT, on_abort);
    _set_purecall_handler([] { fatal("a pure virtual function was called"); });
    _set_invalid_parameter_handler([](const wchar_t*, const wchar_t*, const wchar_t*, unsigned, std::uintptr_t) { fatal("the C library was given a bad argument"); });
}

void set_filter(long(__stdcall* filter)(_EXCEPTION_POINTERS*)) {
    g.filter = filter;
    SetUnhandledExceptionFilter(filter);
}
void keep_filter() { if (g.filter) SetUnhandledExceptionFilter(g.filter); }

void ended() { g.s->over = 1; }

void set_build(const std::string& build) { strncpy_s(g.s->build, build.c_str(), _TRUNCATE); }

void write(_EXCEPTION_POINTERS* crash) noexcept { report(crash); }

bool closed_with_error(const std::string& reason, int code) noexcept {
    if (!g.spare || !g.window) return false;
    if (reason.empty()) std::snprintf(g.reason, sizeof g.reason, "the game closed with code %d", code);
    else std::snprintf(g.reason, sizeof g.reason, "%s", reason.c_str());
    for (char* c = g.reason; *c; ++c)
        if (*c == '\n' || *c == '\r') *c = ' '; // (one line of the report)
    report(nullptr);
    // The launcher takes the log's copy away when it shows the report. One that never does is an older launcher, or could not start.
    for (DWORD waited = 0; g.started_window && waited < g.s->patience; waited += 100, Sleep(100))
        if (GetFileAttributesW(g.s->log_copy) == INVALID_FILE_ATTRIBUTES) return true;
    return false;
}

} // namespace crash_report
