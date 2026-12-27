#pragma once
// ==== discord ==== HOST (not a TU3 feature): Discord Rich Presence. While the game runs, the player's Discord profile shows
// "Playing Skate 3 Community Edition" (the Discord application's name) with the game's icon and, in a playtest build, the build
// number and a button to join the playtest Discord (user, 2026-11-14: "add discord rpc saying like skate 3 and while were doing
// playtesting show a link to click to join the discord to test the playtest / include the game icon i gave you for the app / and
// show the build number"; 2026-12-06: "change the discord rpc so it says Playing Skate 3 Community Edition and have the icon as
// com_icon": the user renamed the application and set its App Icon, which the member list shows beside the player's name).
//
// Discord's local RPC, no library: the Discord app listens on the named pipes \\.\pipe\discord-ipc-0..9. Each message is a
// frame: opcode (uint32, little-endian), JSON length (uint32), UTF-8 JSON.
//   0 HANDSHAKE {"v":1,"client_id":ID} -> a FRAME {"cmd":"DISPATCH","evt":"READY",...}, or a CLOSE frame with the error
//                (4000 "Invalid Client ID")
//   1 FRAME     {"cmd":"SET_ACTIVITY","args":{"pid":PID,"activity":{...}},"nonce":N} -> a FRAME with the same nonce
//                (evt "ERROR" and data.message when Discord refuses the activity)
//   2 CLOSE, 3 PING (answered by 4 PONG with the same payload)
// Discord clears the activity when the pipe closes or the pid exits. A background thread connects, sets the activity (again when
// the game shows another one), answers pings and reconnects every 15 s while Discord is not running (or after it restarts).
//
// ==== discord invites ==== (user, 2026-12-26: "if your in a online session have the invite through discord", "have the rpcs show the
// challenge your doing if your online or in PP") In an online session the activity carries a party (the session's players) and a
// join secret, which turns on Discord's own Invite / Join buttons; no approval by Discord is needed for them (asked the real app:
// SUBSCRIBE ACTIVITY_JOIN is granted without a sign-in). A friend who presses Join gets the secret as a DISPATCH ACTIVITY_JOIN in
// their game, which joins that session (invite(), main.cpp). Their game closed: Discord starts it through the discord-<application
// id> link in the registry (register_launch) and sends the join once it has subscribed, for up to 180 s. The launcher open and the
// game closed: the launcher takes the join and starts the game with --discord-join (launcher/backend/discord_presence.py).
// Discord refuses an activity with both a secret and buttons: the playtest button gives way in a session others can join.
//
// The application (its name "Skate 3 Community Edition", its App Icon and the "com_icon" art asset; "icon" is the old logo) is made
// at discord.com/developers/applications;
// application_id is its Application ID (public, not a secret). Empty = no Discord status.
// Off with config.ini discord_status = off, with --no-discord, and in --hidden runs (tests) unless --discord.
#include <windows.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cctype>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace discord_presence {

inline constexpr const char* application_id = "1571188180726579341"; // the user's "Skate 3 Community Edition" app (2026-11-14)
inline constexpr const char* playtest_invite_url = "https://discord.gg/6TwX3RkGuw";
inline constexpr const char* playtest_button_label = "Join the playtest Discord"; // Discord allows 32 characters
inline constexpr const char* large_image_key = "com_icon";                        // the application's art asset (the game icon)
inline constexpr const char* large_image_text = "Skate 3 Community Edition";      // its hover text

enum Opcode : std::uint32_t { op_handshake = 0, op_frame = 1, op_close = 2, op_ping = 3, op_pong = 4 };

struct Button {
    std::string label, url;
    bool operator==(const Button&) const = default;
};

struct Activity {
    std::string details, state;          // the text lines under the name (2..128 characters each; empty = left out)
    std::string large_image, large_text; // an art asset key and its hover text
    std::int64_t start_unix = 0;         // Discord counts "elapsed" from this Unix time; 0 = none
    std::vector<Button> buttons;         // at most 2; left out while there is a join secret (Discord refuses both)
    std::string party_id;                // ==== discord invites ==== the same for everyone in the session; empty = no party
    int party_size = 0, party_max = 0;
    bool party_open = false;             // anyone may join from the profile; else Discord offers "Ask to Join"
    std::string join_secret;             // what a friend's game gets when they join; empty = nobody can be invited
    bool operator==(const Activity&) const = default;
};

inline std::string json_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 2);
    for (const char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                char escaped[8];
                std::snprintf(escaped, sizeof escaped, "\\u%04x", static_cast<unsigned>(c));
                out += escaped;
            } else {
                out += c;
            }
        }
    }
    return out;
}

inline std::string json_quote(std::string_view text) { return '"' + json_escape(text) + '"'; }

inline std::string activity_json(const Activity& activity) {
    std::string out = "{";
    const auto field = [&out](std::string_view key, const std::string& value) {
        if (out.size() > 1) out += ',';
        out += json_quote(key);
        out += ':';
        out += value;
    };
    if (!activity.details.empty()) field("details", json_quote(activity.details));
    if (!activity.state.empty()) field("state", json_quote(activity.state));
    if (activity.start_unix > 0) field("timestamps", "{\"start\":" + std::to_string(activity.start_unix) + "}");
    if (!activity.large_image.empty()) {
        std::string assets = "{\"large_image\":" + json_quote(activity.large_image);
        if (!activity.large_text.empty()) assets += ",\"large_text\":" + json_quote(activity.large_text);
        field("assets", assets + "}");
    }
    if (!activity.party_id.empty())
        field("party", "{\"id\":" + json_quote(activity.party_id) + ",\"size\":[" + std::to_string(activity.party_size) + "," +
                           std::to_string(activity.party_max) + "],\"privacy\":" + (activity.party_open ? "1" : "0") + "}");
    if (!activity.join_secret.empty()) field("secrets", "{\"join\":" + json_quote(activity.join_secret) + "}");
    if (!activity.buttons.empty() && activity.join_secret.empty()) {
        std::string list = "[";
        for (std::size_t i = 0; i < activity.buttons.size() && i < 2; ++i) {
            if (i) list += ',';
            list += "{\"label\":" + json_quote(activity.buttons[i].label) + ",\"url\":" + json_quote(activity.buttons[i].url) + "}";
        }
        field("buttons", list + "]");
    }
    return out + "}";
}

inline std::string handshake_json(std::string_view client_id) { return "{\"v\":1,\"client_id\":" + json_quote(client_id) + "}"; }

inline std::string set_activity_json(const Activity& activity, unsigned long pid, std::string_view nonce) {
    return "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(pid) + ",\"activity\":" + activity_json(activity) +
           "},\"nonce\":" + json_quote(nonce) + "}";
}

inline std::string subscribe_join_json(std::string_view nonce) {
    return "{\"cmd\":\"SUBSCRIBE\",\"args\":{},\"evt\":\"ACTIVITY_JOIN\",\"nonce\":" + json_quote(nonce) + "}";
}

inline std::string encode_frame(std::uint32_t opcode, std::string_view json) {
    std::string bytes(8 + json.size(), '\0');
    const auto length = static_cast<std::uint32_t>(json.size());
    std::memcpy(bytes.data(), &opcode, 4); // x86 / x64: little-endian, as Discord reads it
    std::memcpy(bytes.data() + 4, &length, 4);
    std::memcpy(bytes.data() + 8, json.data(), json.size());
    return bytes;
}

// The first "key": "text" string value in a JSON message (enough for Discord's evt / nonce / message); empty when absent or
// not a string (null).
inline std::string text_field(std::string_view json, std::string_view key) {
    const std::string needle = '"' + std::string(key) + '"';
    for (std::size_t at = json.find(needle); at != std::string_view::npos; at = json.find(needle, at + 1)) {
        std::size_t i = at + needle.size();
        while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
        if (i >= json.size() || json[i] != ':') continue;
        ++i;
        while (i < json.size() && std::isspace(static_cast<unsigned char>(json[i]))) ++i;
        if (i >= json.size() || json[i] != '"') return {};
        std::string out;
        for (++i; i < json.size() && json[i] != '"'; ++i) {
            if (json[i] == '\\' && i + 1 < json.size()) ++i;
            out += json[i];
        }
        return out;
    }
    return {};
}

// What the game shows: the icon with "Skate 3 Community Edition" as its hover text and the time played; a playtest build
// (launch.bat's BUILD_ID) adds "Playtest build N" and the button to the playtest Discord.
inline Activity game_activity(const std::string& build_id, std::int64_t start_unix) {
    Activity activity;
    activity.large_image = large_image_key;
    activity.large_text = large_image_text;
    activity.start_unix = start_unix;
    if (!build_id.empty()) {
        activity.details = "Playtest build " + build_id;
        activity.buttons.push_back({playtest_button_label, playtest_invite_url});
    }
    return activity;
}

// ==== discord invites ==== A session as a join secret, "s3ce:<game>:<code>": the server's number for it and its lobby code (0: this
// player does not know the code; a public session is joined by its number). It comes back from another player's Discord, so only
// exactly this is taken.
struct Invite {
    std::uint32_t game = 0, code = 0;
    bool operator==(const Invite&) const = default;
};
inline std::string invite_secret(const Invite& invite) { return "s3ce:" + std::to_string(invite.game) + ":" + std::to_string(invite.code); }
inline std::optional<Invite> parse_invite(std::string_view text) {
    Invite invite;
    const char* const end = text.data() + text.size();
    if (!text.starts_with("s3ce:")) return std::nullopt;
    const auto game = std::from_chars(text.data() + 5, end, invite.game);
    if (game.ec != std::errc{} || game.ptr == end || *game.ptr != ':') return std::nullopt;
    const auto code = std::from_chars(game.ptr + 1, end, invite.code);
    if (code.ec != std::errc{} || code.ptr != end || invite.game == 0) return std::nullopt;
    if (invite.code != 0 && (invite.code < 100000 || invite.code > 999999)) return std::nullopt; // (net::lobby_code::valid)
    return invite;
}

// What the player is in: an online session (game != 0) or Party Play; neither: no challenge, and the activity is game_activity.
struct Playing {
    std::string challenge, state;     // "1-Up: Megapark", "Playing online"
    std::uint32_t game = 0, code = 0; // the session, and its lobby code when this player hosts it
    int players = 0, max_players = 0;
    bool is_private = false;
};
// A line Discord takes: at most 128 bytes, never cut inside a character.
inline std::string clip_line(std::string text) {
    if (text.size() <= 128) return text;
    std::size_t end = 128;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
    text.resize(end);
    return text;
}
inline Activity playing_activity(const std::string& build_id, std::int64_t start_unix, const Playing& playing) {
    Activity activity = game_activity(build_id, start_unix);
    if (playing.challenge.empty()) return activity;
    if (!build_id.empty()) activity.large_text += ", playtest build " + build_id; // its line is the challenge's now
    activity.details = clip_line(playing.challenge);
    activity.state = clip_line(playing.state);
    if (playing.game == 0 || playing.max_players < 1) return activity;
    activity.party_id = "skate3-" + std::to_string(playing.game);
    activity.party_size = playing.players;
    activity.party_max = playing.max_players;
    activity.party_open = !playing.is_private;
    // no secret when the invite would not work: a full session, or a private one this player does not have the code of
    if (playing.players < playing.max_players && (!playing.is_private || playing.code != 0)) activity.join_secret = invite_secret({playing.game, playing.code});
    return activity;
}

// The playtest's build number: launch.bat's BUILD_ID (set before it starts the exe). Digits only, else empty (not a playtest).
inline std::string build_id_from_environment() {
    char* value = nullptr;
    std::size_t size = 0;
    std::string id;
    if (_dupenv_s(&value, &size, "BUILD_ID") == 0 && value) id = value;
    std::free(value);
    if (id.empty() || id.size() > 16 || !std::all_of(id.begin(), id.end(), [](unsigned char c) { return std::isdigit(c) != 0; })) return {};
    return id;
}

class Client {
public:
    struct Options {
        std::string client_id;
        Activity activity;
        std::wstring pipe_prefix = L"\\\\.\\pipe\\discord-ipc-"; // + 0..9 (tests use their own)
        std::chrono::milliseconds retry{15000};
        std::chrono::milliseconds spacing{4000}; // between two activities: Discord takes five in 20 s
        unsigned long pid = GetCurrentProcessId();
        bool log = true; // DISCORD lines on stdout (last_run.log in the playtest)
    };
    struct Status {
        int connections = 0, activities_set = 0, pongs = 0;
        bool gave_up = false; // Discord refused the application id or the activity: no retries
    };

    explicit Client(Options options) : options_(std::move(options)), thread_([this] { run(); }) {}
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    ~Client() {
        {
            std::lock_guard lock(mutex_);
            stop_ = true;
        }
        wake_.notify_all();
        if (thread_.joinable()) thread_.join(); // closing the pipe clears the status
    }

    Status status() const {
        std::lock_guard lock(mutex_);
        return status_;
    }
    // Shows another activity: sent when it differs from the last one, `spacing` after it at the earliest (the newest wins).
    void show(Activity activity) {
        std::lock_guard lock(mutex_);
        options_.activity = std::move(activity);
    }
    // The secret of a join the player accepted in Discord, once.
    std::optional<std::string> take_join() {
        std::lock_guard lock(mutex_);
        return std::exchange(join_, std::nullopt);
    }

private:
    enum class Read { frame, idle, broken, stopped };

    Activity wanted() const {
        std::lock_guard lock(mutex_);
        return options_.activity;
    }
    bool stopping() const {
        std::lock_guard lock(mutex_);
        return stop_;
    }
    // Sleeps up to `time`; true (at once) when the client is stopping.
    bool pause(std::chrono::milliseconds time) {
        std::unique_lock lock(mutex_);
        return wake_.wait_for(lock, time, [this] { return stop_; });
    }
    void say(const std::string& line) const {
        if (options_.log) std::cout << ("DISCORD " + line + "\n") << std::flush;
    }

    HANDLE open_pipe() const {
        for (int i = 0; i < 10; ++i) {
            const std::wstring name = options_.pipe_prefix + std::to_wstring(i);
            const HANDLE pipe = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (pipe != INVALID_HANDLE_VALUE) return pipe;
        }
        return INVALID_HANDLE_VALUE;
    }

    static bool write_frame(HANDLE pipe, std::uint32_t opcode, std::string_view json) {
        const std::string bytes = encode_frame(opcode, json);
        DWORD written = 0;
        return WriteFile(pipe, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) && written == bytes.size();
    }

    // n bytes within `timeout`, polling with PeekNamedPipe so a stop is never stuck behind a blocking ReadFile.
    Read read_exact(HANDLE pipe, char* out, DWORD n, std::chrono::milliseconds timeout) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        DWORD got = 0;
        while (got < n) {
            DWORD available = 0;
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) return Read::broken;
            if (available == 0) {
                if (std::chrono::steady_clock::now() >= deadline) return got ? Read::broken : Read::idle;
                if (pause(std::chrono::milliseconds(20))) return Read::stopped;
                continue;
            }
            DWORD read = 0;
            if (!ReadFile(pipe, out + got, std::min(available, n - got), &read, nullptr) || read == 0) return Read::broken;
            got += read;
        }
        return Read::frame;
    }

    Read read_frame(HANDLE pipe, std::uint32_t& opcode, std::string& json, std::chrono::milliseconds timeout) {
        char header[8];
        if (const Read r = read_exact(pipe, header, 8, timeout); r != Read::frame) return r;
        std::uint32_t length = 0;
        std::memcpy(&opcode, header, 4);
        std::memcpy(&length, header + 4, 4);
        if (length > (1u << 20)) return Read::broken;
        json.assign(length, '\0');
        if (length == 0) return Read::frame;
        const Read r = read_exact(pipe, json.data(), length, std::chrono::milliseconds(5000));
        return r == Read::idle ? Read::broken : r;
    }

    // One connection: handshake, the activity, then pings until Discord goes away. True = give up for this run.
    bool session(HANDLE pipe) {
        using namespace std::chrono_literals;
        std::uint32_t opcode = 0;
        std::string json;
        if (!write_frame(pipe, op_handshake, handshake_json(options_.client_id))) return false;
        Read r = read_frame(pipe, opcode, json, 5000ms);
        if (r != Read::frame) {
            if (r != Read::stopped) say("no answer to the handshake: trying again later");
            return false;
        }
        if (opcode == op_close) {
            say("Discord refused the application id (" + text_field(json, "message") + "): no Discord status this run");
            return true;
        }
        if (text_field(json, "evt") != "READY") {
            say("unexpected answer to the handshake: trying again later");
            return false;
        }
        int connection = 0;
        {
            std::lock_guard lock(mutex_);
            connection = ++status_.connections;
        }
        const std::string nonce = std::to_string(++nonce_);
        Activity shown = wanted();
        if (!write_frame(pipe, op_frame, set_activity_json(shown, options_.pid, nonce))) return false;
        auto shown_at = std::chrono::steady_clock::now();
        for (;;) { // the answer carries the nonce; another DISPATCH before it is skipped
            r = read_frame(pipe, opcode, json, 5000ms);
            if (r != Read::frame) {
                if (r != Read::stopped) say("no answer to the status: trying again later");
                return false;
            }
            if (opcode == op_ping) {
                write_frame(pipe, op_pong, json);
                continue;
            }
            if (opcode == op_close) {
                say("Discord closed the connection (" + text_field(json, "message") + "): trying again later");
                return false;
            }
            if (text_field(json, "nonce") != nonce) continue;
            if (text_field(json, "evt") == "ERROR") {
                say("Discord refused the status (" + text_field(json, "message") + ")");
                return true;
            }
            break;
        }
        {
            std::lock_guard lock(mutex_);
            ++status_.activities_set;
        }
        say(connection == 1 ? "status set" : "status set again (Discord restarted)");
        if (!write_frame(pipe, op_frame, subscribe_join_json(std::to_string(++nonce_)))) return false; // ==== discord invites ====
        for (;;) {
            if (pause(std::min(250ms, options_.spacing))) return false;
            if (std::chrono::steady_clock::now() - shown_at >= options_.spacing)
                if (Activity next = wanted(); !(next == shown)) {
                    if (!write_frame(pipe, op_frame, set_activity_json(next, options_.pid, std::to_string(++nonce_)))) return false;
                    shown = std::move(next);
                    shown_at = std::chrono::steady_clock::now();
                }
            DWORD available = 0;
            if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr)) {
                say("Discord went away: trying again every " + std::to_string(options_.retry.count() / 1000) + " s");
                return false;
            }
            if (available == 0) continue;
            r = read_frame(pipe, opcode, json, 5000ms);
            if (r == Read::stopped) return false;
            if (r != Read::frame) {
                say("Discord went away: trying again every " + std::to_string(options_.retry.count() / 1000) + " s");
                return false;
            }
            if (opcode == op_ping) {
                if (write_frame(pipe, op_pong, json)) {
                    std::lock_guard lock(mutex_);
                    ++status_.pongs;
                }
            } else if (opcode == op_close) {
                say("Discord closed the connection (" + text_field(json, "message") + "): trying again later");
                return false;
            } else if (const std::string command = text_field(json, "cmd"); command == "DISPATCH") {
                if (text_field(json, "evt") != "ACTIVITY_JOIN") continue;
                say("a join from Discord");
                std::lock_guard lock(mutex_);
                join_ = text_field(json, "secret");
            } else if (const std::string refused = text_field(json, "message"); !refused.empty()) {
                say("Discord refused " + command + " (" + refused + ")"); // the last activity it took stays up
            } else if (command == "SET_ACTIVITY") {
                std::lock_guard lock(mutex_);
                ++status_.activities_set;
            }
        }
    }

    void run() {
        bool said_waiting = false;
        while (!stopping()) {
            const HANDLE pipe = open_pipe();
            if (pipe == INVALID_HANDLE_VALUE) {
                if (!said_waiting) say("Discord is not running: trying again every " + std::to_string(options_.retry.count() / 1000) + " s");
                said_waiting = true;
                if (pause(options_.retry)) return;
                continue;
            }
            said_waiting = true; // after a session ends, its own line said what happened
            const bool give_up = session(pipe);
            CloseHandle(pipe);
            if (give_up) {
                std::lock_guard lock(mutex_);
                status_.gave_up = true;
                return;
            }
            if (pause(options_.retry)) return;
        }
    }

    Options options_;
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    bool stop_ = false;
    Status status_;
    std::optional<std::string> join_; // ==== discord invites ==== (take_join)
    int nonce_ = 0;
    std::thread thread_; // last: everything above exists before run() starts
};

// ==== discord invites ==== The link Discord opens to start this game for a player who presses Join while it is closed:
// HKCU\Software\Classes\discord-<application id> -> this exe. Written at each start: the folder may have moved.
inline void register_launch() {
    std::wstring exe(32768, L'\0');
    exe.resize(GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size())));
    if (exe.empty()) return;
    const std::string id = application_id;
    const std::wstring key = L"Software\\Classes\\discord-" + std::wstring(id.begin(), id.end());
    const auto set = [&key](const wchar_t* sub, const wchar_t* name, const std::wstring& value) {
        return RegSetKeyValueW(HKEY_CURRENT_USER, (key + sub).c_str(), name, REG_SZ, value.c_str(), static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    };
    if (!(set(L"", nullptr, L"URL:Skate 3 Community Edition") && set(L"", L"URL Protocol", L"") && set(L"\\DefaultIcon", nullptr, exe) &&
          set(L"\\shell\\open\\command", nullptr, L'"' + exe + L'"')))
        std::cout << "DISCORD could not write the link that starts the game from an invite\n";
}

// The process's client and what it was started with (the game thread's).
struct Process {
    std::unique_ptr<Client> client;
    std::string build_id;
    std::int64_t start_unix = 0;
    bool started = false, join_given = false;
    std::optional<Invite> invite;
    std::string shown;
};
inline Process& process() {
    static Process the;
    return the;
}

// ==== discord invites ==== The session the player pressed Join on, until main.cpp has joined it (and resets it).
inline std::optional<Invite>& invite() {
    Process& p = process();
    if (p.client)
        if (const auto secret = p.client->take_join()) {
            p.invite = parse_invite(*secret);
            if (!p.invite) std::cout << "DISCORD that invite is not one of this game's\n";
        }
    return p.invite;
}
// --discord-join SECRET: the launcher took the join (once a process: map travel reads the arguments again).
inline void give_join(std::string_view secret) {
    if (!std::exchange(process().join_given, true)) process().invite = parse_invite(secret);
}
inline bool on() { return process().client != nullptr; }
inline void show(const Playing& playing) {
    Process& p = process();
    if (!p.client) return;
    const Activity activity = playing_activity(p.build_id, p.start_unix, playing);
    const std::string line = activity.details + " | " + activity.state +
                             (activity.party_id.empty() ? "" : " (" + std::to_string(activity.party_size) + " of " + std::to_string(activity.party_max) + ")") +
                             (activity.join_secret.empty() ? "" : ", friends can join");
    if (line != p.shown) std::cout << "DISCORD status: " << (p.shown = line) << '\n';
    p.client->show(activity);
}

// The process's one client: map travel runs the viewer again, and the status stays up across it. `on` false, or no
// application id in this build: one DISCORD line and nothing else. `packaged`: the player's own game folder, which Discord may start.
// Test hook: SKATE3_TEST_DISCORD_PIPE names a stand-in Discord's pipes instead of the real one's.
inline void start_once(bool on, const std::string& build_id, bool packaged) {
    Process& p = process();
    if (std::exchange(p.started, true)) return;
    wchar_t* test_pipe = nullptr;
    std::size_t test_size = 0;
    const bool test = _wdupenv_s(&test_pipe, &test_size, L"SKATE3_TEST_DISCORD_PIPE") == 0 && test_pipe;
    const std::wstring test_prefix = test ? test_pipe : L"";
    std::free(test_pipe);
    on = on || test;
    if (!on) {
        std::cout << "DISCORD status off\n";
        return;
    }
    if (!*application_id) {
        std::cout << "DISCORD no Discord application id in this build: no status\n";
        return;
    }
    Client::Options options;
    options.client_id = application_id;
    p.build_id = build_id;
    p.start_unix = static_cast<std::int64_t>(std::time(nullptr));
    options.activity = game_activity(build_id, p.start_unix);
    if (test) options.pipe_prefix = test_prefix;
    else if (packaged) register_launch();
    std::cout << "DISCORD status on: Skate 3" << (build_id.empty() ? std::string() : ", playtest build " + build_id + " with the playtest Discord button")
              << '\n';
    p.client = std::make_unique<Client>(std::move(options));
}

} // namespace discord_presence
