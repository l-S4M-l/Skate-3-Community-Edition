#pragma once
// ==== crash report ==== What a crash of the game leaves behind: gamedata\crash-reports\crash-<date>_<time>.txt (what happened, when, where in
// the code, every thread's stack, registers, loaded files) and a copy of the run's log beside it, then the launcher's crash window
// (launcher.exe --crash-report FILE; launcher/gui/crash_report_dialog.py), which joins the two and takes personal details out.
// Files on this PC only: nothing here opens a connection, and no memory dump is made, whose bytes could hold chat, names or codes.
// docs/CRASH_REPORTS.md.
#include <filesystem>
#include <string>

struct _EXCEPTION_POINTERS;

namespace crash_report {

struct Setup {
    std::filesystem::path folder;   // where the reports go
    std::filesystem::path log;      // the run's log, copied beside a report
    std::filesystem::path launcher; // launcher.exe; missing: a message box says where the report is
    bool window = true;             // false: a hidden run only writes the report, without the log, and has no watcher
    unsigned patience_ms = 15000;   // how long the launcher may take to start and to show a report (a test: less)
    unsigned freeze_ms = 20000;     // after this long without an answer the game counts as frozen (a test: less)
};

// The first thing in main. This exe started as the watcher of a game (install starts it) waits here for that game's end, reports a crash the
// game could not, and never comes back; any other start goes on at once.
void watch(int argc, char** argv);

// Once, early, on the main thread: from here on a crash is reported. The crash handler, its thread and the watcher are made here, while the
// process is well.
void install(const Setup& setup);

// The process has one exception filter: set_filter sets the game's own, keep_filter puts it back where a plugin or an overlay has set another.
void set_filter(long(__stdcall* filter)(_EXCEPTION_POINTERS*));
void keep_filter();

// The run is over and nothing is left to do: a report of a game that did not answer on its way out (a long save, say) goes.
void ended();

void set_build(const std::string& build); // the build number, once the game has read its own

// For the process's exception filter: returns when the report is written (or after 10 s, so a crash never becomes a hang).
void write(_EXCEPTION_POINTERS* crash) noexcept;

// The game ended by itself with an error it could name (a lost graphics card, no memory). False: no window came up, tell the player here.
bool closed_with_error(const std::string& reason, int code) noexcept;

} // namespace crash_report
