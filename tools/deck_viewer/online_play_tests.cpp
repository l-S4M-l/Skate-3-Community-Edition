// ==== online ==== online_play.hpp's pose conversion on the retail presentation skeleton (research/ONLINE.md):
//   skate3_online_play_tests <SkaterPresentationDB.abin>
// The wire's bone order derived from the skeleton lands on the Skate 2 hierarchy's indices; a posed skater's palette
// goes to the wire and back onto a puppet of the same skin unchanged, directly and through the frame codec (the
// quantized run a server relays).
#include "online_play.hpp"
#include "online_round_pace.hpp"

#include "skate3/anim/animation_banks.hpp"
#include "skate3/anim/animation_frames.hpp"
#include "skate3/online/frames.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace skate3;
namespace op = online_play;

int failures = 0;

void check(bool ok, const std::string& what) {
    if (!ok) {
        ++failures;
        std::cerr << "FAIL: " << what << "\n";
    }
}

std::uint64_t seed = 0x243F6A8885A308D3ull;
float random_unit() { // -1..1
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return static_cast<float>(static_cast<double>(seed >> 11) / 9007199254740992.0 * 2.0 - 1.0);
}

op::Quat multiply(const op::Quat& a, const op::Quat& b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
            a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

float worst_difference(const std::vector<op::Mat4>& a, const std::vector<op::Mat4>& b, std::size_t* where = nullptr) {
    float worst = 0.f;
    for (std::size_t j = 0; j < a.size() && j < b.size(); ++j)
        for (std::size_t k = 0; k < 16; ++k)
            if (const float d = std::fabs(a[j][k] - b[j][k]); d > worst) {
                worst = d;
                if (where) *where = j;
            }
    return worst;
}

// ==== custom items ==== What another player's item leaves on disk: one sealed file, which this PC's key alone opens.
void item_cache() {
    namespace items = online::items;
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "skate3_item_cache_test";
    std::error_code ec;
    fs::remove_all(dir, ec);
    items::Item item;
    item.pack = "their_pack";
    item.key = "tee";
    item.name = "Tee";
    item.model = 0x9ca4448c26d404ceull;
    items::Item::Texture t;
    t.width = t.height = 4;
    t.data.assign(items::texture_bytes(t.format, 4, 4), 0);
    item.textures.push_back(t);
    const auto bytes = items::encode_item(item);
    const items::ItemRef ref{0xCE5C000000000001ull, online::sha256(bytes), static_cast<std::uint32_t>(bytes.size())};
    const auto key = items::cache_key({}, online::Bytes{1}), other_key = items::cache_key({}, online::Bytes{2}); // two PCs
    const auto file = dir / (online_items::hash_text(ref.hash) + ".s3cx");
    const auto settle = [](online_items::Exchange& game) { // until the worker has checked everything
        for (int k = 0; k < 5000 && game.checking(); ++k) {
            game.tick(0);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    };
    const auto wear = [&](online_items::Exchange& game, std::optional<online::Key32> with) { // how many requests it makes
        game.set_cache(dir, with);
        game.manifest(7, {ref});
        settle(game);
        return game.take_requests().size();
    };
    const auto receive = [&](online_items::Exchange& game) {
        items::ServerItemMessage m;
        m.kind = items::ServerItemMessage::Kind::Chunk;
        m.hash = ref.hash;
        m.total = ref.size;
        m.data = bytes;
        game.chunk(m);
        settle(game);
        return game.take_ready().size();
    };
    const auto entries = [&] { return std::distance(fs::directory_iterator(dir, ec), fs::directory_iterator()); };
    { online_items::Exchange game; check(wear(game, key) == 1 && receive(game) == 1 && entries() == 1 && fs::exists(file), "a received item leaves one sealed file"); }
    { online_items::Exchange game; check(wear(game, key) == 0 && game.take_ready().size() == 1, "which the next session opens"); }
    { online_items::Exchange game; check(wear(game, other_key) == 1 && !fs::exists(file), "another PC asks the server and drops it"); }
    { online_items::Exchange game; check(wear(game, std::nullopt) == 1 && receive(game) == 1 && entries() == 0, "without a machine ID nothing is kept"); }

    const auto pack = online_items::memory_item_pack(item, dir / online_items::hash_text(ref.hash));
    check(entries() == 0 && pack.items.size() == 1 && assets::decode_image_file(pack.items[0].image).has_value(), "its picture is read from memory, not from disk");

    // an older build's cache: its containers and folders go, everything else stays
    const auto old = online_items::hash_text(online::sha256(ref.hash));
    fs::create_directories(dir / old, ec);
    online_items::write_file(dir / old / "image.png", bytes);
    online_items::write_file(dir / (old + ".s3ci"), bytes);
    online_items::write_file(file, bytes);
    online_items::write_file(dir / "notes.s3ci", bytes);
    fs::create_directories(dir / "mine", ec);
    check(online_items::clear_open_cache(dir) == 2 && entries() == 3 && fs::exists(file) && fs::exists(dir / "notes.s3ci") && fs::exists(dir / "mine"), "the old readable cache is cleared, nothing else");
    check(online_items::clear_open_cache(dir) == 0 && online_items::clear_open_cache(dir / "none") == 0, "and the next start finds nothing");
    fs::remove_all(dir, ec);
}

// ==== online motion ==== The playout on this game's frame clock (Session::frame_time): a rider at the online speed (61.5
// ticks a second, runs of three) watched at 144 frames a second with uneven frame times. Once the arrivals have settled,
// every frame's step of the moment shown is the frame's own length at the sender's pace (within the gentle closing on the
// target, a hundredth), so the other skater moves exactly as far as this game's clock moved; it never stops or goes back.
// A clock read at another point of the frame (the old steady_clock in Session::update) breaks exactly this.
void playout_tests() {
    op::Playout playout;
    const double pace = 61.5 / 60.0; // the sender's ticks a local tick (local ticks = frame clock x 60)
    double clock = 0.0, sent = 0.0;  // seconds; the sender's ticks so far
    std::uint32_t delivered = 0;
    std::optional<std::pair<double, double>> previous; // (moment, local ticks)
    double worst = 0.0;
    int stalled = 0, back = 0, measured = 0;
    for (int frame = 0; frame < 144 * 20; ++frame) {
        const double length = (1.0 / 144.0) * (1.0 + 0.35 * static_cast<double>(random_unit())); // an uneven frame
        clock += length;
        sent += length * 61.5;
        // the runs that came since the last frame: three ticks each, all on this frame
        while (static_cast<double>(delivered + 3) <= sent - 2.0) { // two ticks of link
            for (int k = 0; k < 3; ++k) playout.arrived(clock * 60.0, ++delivered);
            playout.allowance = 3;
        }
        const auto moment = playout.next(clock * 60.0);
        if (!moment) continue;
        if (previous && clock > 8.0) { // settled: the arrivals' window is full
            const double step = *moment - previous->first, local = clock * 60.0 - previous->second;
            worst = std::max(worst, std::fabs(step / (local * pace) - 1.0));
            if (step <= 0.0) ++(step < 0.0 ? back : stalled);
            ++measured;
        }
        previous = std::pair<double, double>{*moment, clock * 60.0};
    }
    check(measured > 1000, "the playout shows a moment every frame");
    check(stalled == 0 && back == 0, "the moment shown never stops or goes back (" + std::to_string(stalled) + " stopped, " + std::to_string(back) + " back)");
    check(worst < 0.03, "each frame's step is the frame's length at the sender's pace (worst " + std::to_string(worst * 100.0) + "% off)");
}

// The player's pictures a look sends: a moving one as a still only while nothing but the face and the hands wears it.
void picture_tests() {
    const auto line = [](const std::string& slot, const std::string& file) { return "stamp_png\t" + slot + "\t0\t0\t1\t0\t0\t0\tlocal-png:" + file + "\tr1\n"; };
    const auto worn = [](const std::string& text) { return online_items::worn_pictures(text); };
    const auto face = worn(line("TattooFace", "a.gif") + line("TattooHand", "a.gif"));
    check(face.size() == 1 && face[0].still, "a GIF on the face and a hand goes once, as a still");
    for (const auto& text : {line("TattooFace", "a.gif") + line("OuterTorso", "a.gif"), line("OuterTorso", "a.gif") + line("TattooFace", "a.gif")}) {
        const auto both = worn(text);
        check(both.size() == 1 && !both[0].still && both[0].key == face[0].key, "on a shirt too it goes moving, under the same key");
    }
    const auto two = worn(line("TattooFace", "a.gif") + line("GripGraphic", "b.gif") + line("TattooHand", "c.png"));
    check(two.size() == 3 && two[0].still && !two[1].still && !two[2].still, "each picture for itself; a PNG is a still anyway");
}

// ==== steady ==== What goes to and fro many times a second is not shown, and what rides, falls and cameras do is (steady.hpp, keep_steady, flashes).
void steady_tests() {
    const auto hidden = [](const auto& at) { // frames of five seconds not shown, at 60 a second
        Steady steady;
        int count = 0;
        for (int frame = 0; frame < 300; ++frame) count += steady(at(frame), frame / 60.) ? 0 : 1;
        return count;
    };
    const auto swing = [](double hz, double steps) { return [=](int frame) { return std::vector<float>{static_cast<float>(steps * std::sin(frame / 60. * hz * 6.283185)), 0.f}; }; };
    check(hidden(swing(2., 40.)) == 0 && hidden(swing(20., .4)) == 0, "a swing twice a second is shown, and one smaller than a step");
    check(hidden(swing(5., 4.)) > 200 && hidden(swing(12., 40.)) > 240, "one five or twelve times a second is not");
    Steady lenient{10};
    int lenient_hidden = 0;
    for (int frame = 0; frame < 300; ++frame) lenient_hidden += lenient({static_cast<float>(4. * std::sin(frame / 60. * 4.5 * 6.283185))}, frame / 60.) ? 0 : 1;
    check(lenient_hidden == 0, "nine turns a second are shown where ten are");
    check(hidden([](int frame) { return std::vector<float>{(frame / 3 % 2 ? 1.f : -1.f) * (4.f + frame), 0.f}; }) > 240, "nor one that grows");
    check(hidden([](int frame) { return std::vector<float>{frame * 6.f, 0.f}; }) == 0, "a ride at 90 m/s is shown");
    check(hidden([](int frame) { return std::vector<float>{frame / 3 * 40.f, 0.f}; }) > 240, "jumps ahead of 10 m, twenty a second, are not");
    check(hidden([](int frame) { return std::vector<float>{frame / 20 % 2 * 400.f, 0.f}; }) == 0 && hidden([](int frame) { return std::vector<float>{frame / 12 % 2 * 400.f, 0.f}; }) == 0,
          "three returns to a marker a second are shown, five jumps too");
    for (const std::size_t way : {0, 1, 2}) { // on a ride of ten seconds, after coming from nowhere: to and fro along it, up and down, and across
        check(hidden([way](int frame) {
            std::vector<float> at{100.f + frame * .8f, frame < 5 ? -4e6f : 20.f, 300.f};
            if (frame >= 60) at[way] += frame / 3 % 2 * 8.f;
            return at;
        }) > 200, "nor to and fro on a ride, whichever way (" + std::to_string(way) + ")");
    }
    const auto rings = [](int frames) { return [=](int frame) { const double a = 6.283185 * frame / frames; return std::vector<float>{static_cast<float>(frame * .8 + 4. * std::cos(a)), static_cast<float>(4. * std::sin(a))}; }; };
    check(hidden(rings(30)) == 0 && hidden(rings(10)) > 200 && hidden(rings(5)) > 200 && hidden(rings(3)) > 200, "rings are shown twice a second, not six times and more");
    Steady steady;
    int back_at = 0;
    for (int frame = 0; frame < 400; ++frame) {
        const bool shown = steady({frame < 120 && frame / 3 % 2 ? 40.f : 0.f}, frame / 60.);
        if (shown && frame > 120 && !back_at) back_at = frame;
    }
    check(back_at > 220 && back_at < 250, "two seconds after it stops it is shown again (frame " + std::to_string(back_at) + ")");

    // a skater and its camera in play: the skater rides, and one thing at a time goes to and fro twenty times a second
    int held = 0, kept = 0; // the frames that are held, and those with their last steady picture, which does not move
    const auto watch = [&held, &kept](const auto& change) { // the frames of the last second of three with the skater, and with its camera
        op::Remote remote;
        std::pair<int, int> seen;
        held = kept = 0;
        op::Mat4 last{};
        for (int frame = 0; frame < 180; ++frame) {
            op::RemoteView view;
            const float along = frame * .2f;
            view.root = op::rigid({}, along, 0.f, 0.f);
            view.pose.assign(op::wire_bones, online::Bone{1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f});
            for (std::size_t k = 2; k <= 8; ++k) view.pose[k][9] = .1f; // (spine and neck: the head is 70 cm over the hips)
            view.camera = op::rigid({}, along - 3.f, 1.5f, 0.f);
            view.camera_fov = 60.f;
            change(view, frame / 3 % 2 == 1);
            op::keep_steady(remote, view, frame / 60.);
            const bool live = view.camera && (*view.camera)[12] > along - 4.f; // (the ride goes on: a picture kept is left behind)
            if (frame >= 120) { seen.first += !view.pose.empty(); seen.second += live; held += view.held; kept += view.camera && !live && *view.camera == last; }
            last = view.camera.value_or(op::identity());
        }
        return seen;
    };
    using Seen = std::pair<int, int>;
    check(watch([](op::RemoteView&, bool) {}) == Seen{60, 60} && !held, "a rider and their camera are shown");
    check(watch([](op::RemoteView& v, bool) { v.pose.clear(); }) == Seen{0, 0} && !held && !kept, "one who is gone is not held");
    check(watch([](op::RemoteView& v, bool odd) { v.pose[1][9] = odd ? 2.f : 0.f; }) == Seen{0, 60} && held == 60, "a skater going up and down is not shown, but held: who watches stays with them");
    check(watch([](op::RemoteView& v, bool odd) { v.pose[1][10] = odd ? 1.f : 0.f; }) == Seen{0, 60}, "nor one going from side to side");
    check(watch([](op::RemoteView& v, bool odd) { v.pose[25][9] = odd ? 2.f : 0.f; }) == Seen{0, 60}, "nor one whose board does");
    check(watch([](op::RemoteView& v, bool odd) { if (odd) v.pose[2][8] = .5f; }) == Seen{0, 60}, "nor one whose upper body does");
    check(watch([](op::RemoteView& v, bool odd) { if (odd) { v.pose[1][6] = 1.f; v.pose[1][7] = 0.f; } }) == Seen{0, 60}, "nor one turned over and back");
    const auto no_board = [](op::RemoteView& v) { v.pose[25][0] = v.pose[25][1] = v.pose[25][2] = 0.f; };
    check(watch([&](op::RemoteView& v, bool odd) { if (odd) no_board(v); }) == Seen{0, 60}, "nor one whose board blinks");
    check(watch([&](op::RemoteView& v, bool) { no_board(v); }) == Seen{60, 60}, "one who has none is shown");
    check(watch([](op::RemoteView& v, bool odd) { if (odd) v.pose.clear(); }) == Seen{0, 0} && kept == 60, "nor one who comes and goes, and the view on them does not go to and fro with it");
    check(watch([](op::RemoteView& v, bool odd) { v.turn_wait = odd; }) == Seen{0, 60}, "nor one skating through another's turn and not");
    check(watch([](op::RemoteView& v, bool odd) { if (odd) (*v.camera)[13] = 4.f; }) == Seen{60, 0} && held == 60 && kept == 60, "a camera going up and down is not used, its skater is shown from where it last was steady");
    check(watch([](op::RemoteView& v, bool odd) { if (odd) *v.camera = op::rigid({0.f, 1.f, 0.f, 0.f}, (*v.camera)[12], 1.5f, 0.f); }) == Seen{60, 0} && kept == 60, "nor one looking to and fro");
    check(watch([](op::RemoteView& v, bool) { v.pose.resize(1); }) == Seen{0, 0} && !kept, "and none of a skater without a skater's bones");
    // a Hall of Meat bail (user 2027-01-01: "hall of meat spectate breaks")
    const auto bail = [](double thrown, double rolls) { // frames of three seconds without the skater, and without a camera: off at `thrown` m/s after one second, over and over `rolls` times a second
        op::Remote remote;
        std::pair<int, int> gone;
        for (int frame = 0; frame < 180; ++frame) {
            op::RemoteView view;
            const double t = std::max(0., frame / 60. - 1.), a = 6.283185 * rolls * t;
            const float x = static_cast<float>(t * thrown), y = static_cast<float>(20. + .3 * std::cos(a)), z = static_cast<float>(.3 * std::sin(a));
            view.root = op::rigid({}, x, y, z);
            view.pose.assign(op::wire_bones, online::Bone{1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f});
            view.camera = op::rigid({}, x - 3.f, 21.5f, 0.f);
            op::keep_steady(remote, view, frame / 60.);
            gone.first += view.pose.empty(), gone.second += !view.camera;
        }
        return gone;
    };
    check(bail(20., 4.) == Seen{0, 0}, "a skater tumbling four times a second is shown, through their camera");
    check(bail(600., 1.) == Seen{0, 0}, "one thrown off at 600 m/s too, and the view on them does not fall back to who watches");
    op::Remote remote;
    op::RemoteView view;
    view.pose.assign(op::wire_bones, online::Bone{1.f, 1.f, 1.f, 1.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, 0.f, 1.f});
    view.camera = op::rigid({}, 0.f, 900.f, 0.f);
    view.camera_fov = 170.f;
    op::keep_steady(remote, view, 0.);
    check(view.camera && std::fabs((*view.camera)[13] - 15.f) < 1e-3f && view.camera_fov == 110.f, "a camera stays within 15 m of its skater and a field of view a game has");

    // moving pictures
    const auto picture = [](std::uint32_t ms, std::size_t count, const auto& colour) { // `count` frames of 16 x 16
        assets::StreamedCasGraphic out;
        out.frame_ms = ms;
        for (std::size_t f = 0; f < count; ++f) {
            auto t = std::make_shared<assets::SkateTexture>();
            t->width = t->height = 16;
            for (std::size_t p = 0; p < 256; ++p)
                for (const int c : std::array<int, 4>(colour(f, p % 16, p / 16))) t->rgba.push_back(static_cast<std::uint8_t>(c));
            out.frames.push_back(std::move(t));
        }
        return out;
    };
    using Rgba = std::array<int, 4>;
    const auto blink = [](Rgba a, Rgba b) { return [=](std::size_t f, std::size_t, std::size_t) { return f % 2 ? a : b; }; };
    check(online_items::flashes(picture(50, 2, blink({255, 255, 255, 255}, {0, 0, 0, 255}))) && online_items::flashes(picture(80, 2, blink({255, 0, 0, 255}, {0, 0, 255, 255}))) &&
          online_items::flashes(picture(80, 2, blink({0, 0, 0, 255}, {0, 0, 0, 0}))), "a picture that blinks in black and white, in colours or away and back flashes");
    check(!online_items::flashes(picture(400, 2, blink({255, 255, 255, 255}, {0, 0, 0, 255}))) && !online_items::flashes(picture(50, 2, blink({128, 128, 128, 255}, {120, 120, 120, 255}))), "slowly or faintly it does not");
    check(!online_items::flashes(picture(80, 16, [](std::size_t f, std::size_t x, std::size_t y) { return (x + 16 - f) % 16 < 4 && y > 5 && y < 10 ? Rgba{255, 255, 255, 255} : Rgba{0, 0, 0, 255}; })), "nor something that moves through it");
    check(online_items::flashes(picture(42, 24, [](std::size_t f, std::size_t x, std::size_t) { const int v = f < 3 ? 0 : (f + x / 8) % 2 ? 210 : 160; return Rgba{v, v, v, 255}; })), "halves that swap after a black start flash");
    const auto corner = [](std::size_t side, int light) { return [=](std::size_t f, std::size_t x, std::size_t y) { const int v = f % 2 && x < side && y < side ? light : 100; return Rgba{v, v, v, 255}; }; };
    check(online_items::flashes(picture(42, 2, corner(4, 255))) && !online_items::flashes(picture(42, 2, corner(4, 150))) && !online_items::flashes(picture(42, 2, corner(2, 255))), "a corner does when it is bright and not tiny");
}

// ==== round pace ==== What a round takes of the other players' facts, and when it hurries (online_round_pace.hpp).
void round_pace_tests() {
    constexpr std::uint32_t second = 1u << 20; // the first tick after the first sync point
    FactsOrder honest;
    check(honest.next(0, 0, false) && honest.next(0, 1, false) && honest.next(0, 400, false) && honest.next(0, 401, true) && honest.next(0, second, false) && honest.next(1, second, false) &&
          honest.next(1, second + 1, false) && honest.next(4, 7, false), "facts tick by tick, after a stall, a sync point and in a new run are taken");
    FactsOrder order;
    check(order.next(1, 10, false) && !order.next(1, 10, false) && !order.next(1, 9, false) && !order.next(0, 500, false) && order.next(1, 11, false), "a tick sent twice, an earlier one and an ended run's are not");
    check(order.next(1, 12, true) && !order.next(1, 13, false) && !order.next(1, 13, true) && order.next(1, second, false), "nor one after the last before a sync point");
    const auto ran = [](double hung, int fps) { // the ticks a game makes in a minute that is told all the time that the others are ahead
        OwnPace pace;
        int made = 0;
        double last = 0.;
        for (int frame = 1; frame <= 60 * fps; ++frame) {
            const double now = double(frame) / fps;
            if (now < hung) continue;
            for (int step = 0; step < 60 / fps; ++step) {
                pace.tick(now - std::exchange(last, now));
                ++made;
                for (int extra = 0; extra < 3 && pace.hurry(); ++extra) ++made;
            }
        }
        return made;
    };
    for (const int fps : {60, 30, 20, 10}) {
        check(ran(0., fps) <= 4090, "nobody's word makes a minute more than 68 seconds long");
        check(ran(20., fps) >= 3600 && ran(20., fps) <= 4090, "a game that hung for twenty seconds, before the round or in it, catches up");
    }
}

// ==== custom textures ==== a player whose custom things are switched off is not asked for them; switched on again, they are asked for.
void textures_off_tests() {
    online_items::Exchange exchange;
    std::set<std::uint64_t> off{7};
    exchange.set_known([&](std::uint64_t user, std::uint64_t) { return off.contains(user); });
    const auto worn = [](std::uint8_t item) { online_items::items::ItemRef r; r.key = online_items::picture_tag | item; r.hash.fill(item); r.size = 10; return std::vector{r}; };
    exchange.manifest(7, worn(1));
    check(exchange.take_requests().empty() && exchange.wears(7, online_items::picture_tag | 1), "switched off: nothing asked for, what they wear is known");
    exchange.manifest(8, worn(2));
    check(exchange.take_requests().size() == 1, "another player's are asked for as ever");
    off.clear();
    exchange.manifest(7, std::vector(*exchange.worn_by(7)));
    check(exchange.take_requests().size() == 1, "switched on again: asked for now");
}

// ==== item limits ==== the most the player lets their game load: a bigger item is not asked for, one with more triangles not used.
void item_limit_tests() {
    namespace items = online::items;
    const auto ref = [](std::uint64_t key, std::uint8_t hash, std::uint32_t size) { items::ItemRef r; r.key = key; r.hash.fill(hash); r.size = size; return r; };
    const std::uint64_t skeleton = 0xCE61000000000001ull, part = 0xCE62000000000001ull;
    check(online_items::is_character_item_key(skeleton) && online_items::is_character_item_key(part) && !online_items::is_character_item_key(0xCE5C000000000001ull), "a character's items");
    {
        online_items::Exchange game;
        game.set_wanted({100, 1});
        game.manifest(7, {ref(1, 1, 100), ref(2, 2, 101)});
        check(game.take_requests().size() == 1, "an item past the player's size is not asked for");
        game.manifest(8, {ref(skeleton, 3, 10), ref(part, 4, 60), ref(part + 1, 5, 60)});
        check(game.take_requests().empty(), "nor any of a character past it");
        game.set_wanted({130, 1});
        game.manifest(8, {ref(skeleton, 3, 10), ref(part, 4, 60), ref(part + 1, 5, 60)});
        check(game.take_requests().size() == 3, "all of one within it");
    }
    items::Item item;
    item.pack = "their_pack"; item.key = item.name = "Tee"; item.model = 1;
    items::Item::Texture t;
    t.width = t.height = 4;
    t.data.assign(items::texture_bytes(t.format, 4, 4), 0);
    item.textures.push_back(t);
    items::Item::Shape m;
    m.joints = {"Hips"};
    m.positions = {{0.f, 1.f, 0.f}, {0.1f, 1.f, 0.f}, {0.f, 1.1f, 0.f}};
    m.normals.assign(3, {0.f, 0.f, 1.f}); m.uvs.resize(3); m.joint_index.resize(3); m.weights.assign(3, {1.f, 0.f, 0.f, 0.f});
    m.indices = {0, 1, 2, 0, 1, 2};
    item.slot = "OuterTorso";
    item.meshes.push_back(m);
    const auto bytes = items::encode_item(item);
    for (const std::size_t triangles : {1u, 2u}) {
        online_items::Exchange game;
        game.set_wanted({items::MAX_ITEM, triangles});
        items::ServerItemMessage chunk;
        chunk.kind = items::ServerItemMessage::Kind::Chunk;
        chunk.hash = online::sha256(bytes); chunk.total = static_cast<std::uint32_t>(bytes.size()); chunk.data = bytes;
        game.manifest(7, {{5, chunk.hash, chunk.total}});
        game.chunk(chunk);
        for (int k = 0; k < 5000 && game.checking(); ++k) { game.tick(0); std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
        check(game.take_ready().size() == (triangles == 2 ? 1u : 0u), "an item of 2 triangles is used up to the player's limit");
    }
}

// A character cut into parts shares few points between them, whatever order its file lists its triangles in (scattered here).
void character_parts_tests() {
    namespace items = online::items;
    constexpr std::uint32_t side = 60, line = side + 1;
    std::vector<float> points, uvs;
    std::vector<std::uint32_t> corners;
    for (std::uint32_t y = 0; y < line; ++y)
        for (std::uint32_t x = 0; x < line; ++x) {
            points.insert(points.end(), {float(x) / side, 1.8f * float(y) / side, 0.f});
            uvs.insert(uvs.end(), {float(x) / side, float(y) / side});
        }
    for (std::uint32_t i = 0; i < side * side; ++i) {
        const auto q = i * 1009 % (side * side), a = q / side * line + q % side;
        corners.insert(corners.end(), {a, a + 1, a + line, a + line, a + 1, a + line + 1});
    }
    const auto n = [](std::size_t v) { return std::to_string(v); };
    std::string json = R"({"asset":{"version":"2.0"},"nodes":[{"name":"Hips","children":[1]},{"mesh":0}],"skins":[{"joints":[0]}],)"
        R"("meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},"indices":2}]}],"accessors":[{"bufferView":0,"componentType":5126,"count":)" + n(line * line) +
        R"(,"type":"VEC3"},{"bufferView":1,"componentType":5126,"count":)" + n(line * line) + R"(,"type":"VEC2"},{"bufferView":2,"componentType":5125,"count":)" + n(corners.size()) +
        R"(,"type":"SCALAR"}],"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":)" + n(points.size() * 4) + R"(},{"buffer":0,"byteOffset":)" + n(points.size() * 4) +
        R"(,"byteLength":)" + n(uvs.size() * 4) + R"(},{"buffer":0,"byteOffset":)" + n((points.size() + uvs.size()) * 4) + R"(,"byteLength":)" + n(corners.size() * 4) +
        R"(}],"buffers":[{"byteLength":)" + n((points.size() + uvs.size() + corners.size()) * 4) + "}]}";
    while (json.size() % 4) json += ' ';
    const auto bytes = static_cast<std::uint32_t>((points.size() + uvs.size() + corners.size()) * 4), text = static_cast<std::uint32_t>(json.size());
    const std::uint32_t head[] = {0x46546C67u, 2u, 28 + text + bytes, text, 0x4E4F534Au}, bin[] = {bytes, 0x004E4942u};
    const auto file = std::filesystem::temp_directory_path() / "skate3_online_play_tests_character.glb";
    {
        skate3::io::ofstream out(file, std::ios::binary | std::ios::trunc);
        const auto put = [&](const void* data, std::size_t size) { out.write(static_cast<const char*>(data), static_cast<std::streamsize>(size)); };
        put(head, sizeof head); put(json.data(), json.size()); put(bin, sizeof bin);
        put(points.data(), points.size() * 4); put(uvs.data(), uvs.size() * 4); put(corners.data(), corners.size() * 4);
    }
    const auto id = assets::full_character_id("pack", "man");
    assets::set_full_characters({{"pack", "Pack", "man", "Man", id, false, file, {}}});
    items::Limits limits;
    limits.indices = 6000; // 2000 triangles a part
    std::string why;
    const auto made = online_items::make_character_items(id, limits, why);
    check(made && made->size() == 5, "7200 triangles go as a skeleton and four parts " + why);
    if (made && made->size() == 5) {
        std::vector<items::Item> got;
        for (const auto& [key, item] : *made) got.push_back(items::decode_item(item));
        const std::vector<const items::Item*> parts{&got[1], &got[2], &got[3], &got[4]};
        const auto whole = online_items::assemble_character(got[0], parts);
        std::size_t triangles = 0;
        for (const auto& p : whole.primitives) triangles += p.indices.size() / 3;
        check(triangles == 7200 && whole.vertex_count() < line * line * 5 / 4, "whole again, with " + n(whole.vertex_count()) + " points for its " + n(line * line));
    }
    assets::set_full_characters({});
    std::filesystem::remove(file);
}

// ==== live rename ==== when the second connection, under the new name, takes over from the player's old self (user 7).
void rename_tests() {
    using Next = op::Rename::Next;
    using Kind = online::ServerMessage::Kind;
    const auto signed_in = [] { online::ClientEvent e; e.kind = online::ClientEvent::Kind::SignedIn; e.user_id = 8; return e; };
    const auto said = [](Kind kind, std::uint64_t who, std::uint8_t code = 0) {
        online::ClientEvent e;
        e.message.kind = kind;
        e.message.code = code;
        e.message.user_id = e.message.host = who;
        return e;
    };
    const auto closed = [](online::Disconnect::Kind kind, std::uint8_t code) {
        online::ClientEvent e;
        e.kind = online::ClientEvent::Kind::Disconnected;
        e.disconnect = {kind, code, {}};
        return e;
    };
    op::Rename free{"New", 0};
    check(free.hear(signed_in(), 7) == Next::done && free.user_id == 8, "in no game: once signed in");
    op::Rename member{"New", 3};
    check(member.hear(signed_in(), 7) == Next::join && member.hear(said(Kind::PlayNowResult, 0, online::play_now::JOINED), 7) == Next::wait && member.hear(said(Kind::GameJoined, 5), 7) == Next::done &&
          !member.handing && member.heard.size() == 3, "in another player's game: once in it, with all it was told");
    op::Rename host{"New", 3};
    host.hear(signed_in(), 7);
    check(host.hear(said(Kind::GameJoined, 7), 7) == Next::ask_host && host.handing && host.hear(said(Kind::HostChanged, 5), 7) == Next::wait && host.hear(said(Kind::HostChanged, 8), 7) == Next::done,
          "in the player's own game: once it hosts that");
    check(op::Rename{"New", 3}.hear(said(Kind::PlayNowResult, 0, online::play_now::FULL), 7) == Next::failed && op::Rename{"New"}.hear(closed(online::Disconnect::Kind::Unreachable, 0), 7) == Next::failed,
          "a full game or no answer: the old name stays");
    check(op::Rename{"New"}.hear(closed(online::Disconnect::Kind::Closed, online::leave::KICKED_FOR_NICKNAME), 7) == Next::refused, "and so it does when the server refuses the new one");
}

// ==== AFK ==== ten minutes without input, a warning before; the next input ends it, but never one set by hand.
void afk_tests() {
    using Event = op::Afk::Event;
    op::Afk afk;
    afk.last_input = 100.0;
    check(afk.step(669.9, false) == Event::none && !afk.on(), "nothing for nine and a half minutes");
    check(afk.step(670.0, false) == Event::warning && afk.step(671.0, false) == Event::none, "then one warning");
    check(afk.step(680.0, true) == Event::none && afk.step(1249.0, false) == Event::none, "an input starts the ten minutes again");
    check(afk.step(1251.0, false) == Event::warning && !afk.on() && afk.step(1280.0, false) == Event::away && afk.on(), "ten minutes still: AFK");
    check(afk.step(5000.0, false) == Event::none && afk.on(), "said once");
    check(afk.step(5001.0, true) == Event::back && !afk.on() && afk.step(5002.0, false) == Event::none, "the next input ends it");
    afk.by_hand = true;
    check(afk.step(5003.0, true) == Event::none && afk.on() && afk.step(9000.0, false) == Event::none && afk.on(), "one set by hand stays, whatever the player does");
    afk.by_hand = false;
    check(afk.step(9001.0, true) == Event::none && !afk.on(), "until it is turned off");
    op::Remote other;
    int taken = 0;
    for (int frame = 0; frame < 600; ++frame) // AFK, back, AFK ... in every frame for ten seconds
        if (const std::uint32_t flags = frame % 2 ? 0u : op::Afk::FLAG; other.takes(flags, frame / 60.0)) other.afk = flags != 0, ++taken;
    check(taken == 5, "a player's changes are told five times in ten seconds at most: " + std::to_string(taken));
    check(!other.takes(other.afk ? op::Afk::FLAG : 0u, 20.0) && other.takes((other.afk ? op::Afk::FLAG : 0u) | online_teams::pick_flags(1), 20.0), "one that stays is not told, the next one is");
    // ==== spectator ==== by choice: never told as idle, no input ends it, and the others hear of it
    op::Afk watcher;
    watcher.spectator = true;
    check(watcher.step(5000.0, false) == Event::none && watcher.step(5001.0, true) == Event::none && watcher.step(9000.0, false) == Event::none && watcher.on(), "a spectator stays one, input or not");
    op::Remote seen;
    seen.afk = true;
    check(seen.takes(op::Afk::FLAG | op::Afk::SPECTATOR, 0.0), "an AFK player who turns spectator is told");
    seen.spectator = true;
    check(!seen.takes(op::Afk::FLAG | op::Afk::SPECTATOR, 9.0) && seen.takes(op::Afk::FLAG, 9.0), "and one who goes AFK again");
    // whose turn it is: a player waits until tick 130, then plays, then waits again from 160, at 60 and at 30 frames a second (send_local's runs)
    for (const std::uint32_t step : {1u, 2u}) {
        std::map<std::uint32_t, op::net::NetFrame> frames;
        for (std::uint32_t tick = 100, last = 99; tick < 190; last = tick, tick += step) {
            const std::uint32_t interval = tick >= 130 && tick < 160 ? op::net::PLAYING_INTERVAL : op::net::INTERVAL;
            if (auto& frame = frames[tick]; tick / interval != last / interval) frame.pose.emplace();
        }
        const auto plays = [&](std::uint32_t tick) { return op::plays_at(frames, frames.find(tick)); };
        check(!plays(100) && !plays(128) && plays(148) && plays(158) && !plays(178) && !plays(188), "who plays is told by how close their poses are");
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "usage: skate3_online_play_tests <SkaterPresentationDB.abin>\n";
        return 2;
    }
    try {
        playout_tests();
        item_cache();
        picture_tests();
        steady_tests();
        round_pace_tests();
        textures_off_tests();
    item_limit_tests();
    character_parts_tests();
        afk_tests();
        rename_tests();
        auto bank = std::make_shared<anim::abin::Bank>(anim::abin::Bank::load(argv[1]));
        bank->validate_positional_parts();
        const auto pres = anim::AnimationFrames::from_banks(anim::AnimationBanks{{bank}, {"SkaterPresentationDB"}});
        std::vector<anim::Sqt> bind;
        for (const auto& words : pres.named_pose("RIG_TPOSE").samples) bind.push_back(anim::sqt_from_words(words));
        op::Rig rig = op::Rig::make(pres.bone_names, pres.parents, bind);
        rig.ratios = {-0.55f, -0.5f, -0.3f, -0.9f}; // animation/twistbones (research/HAND_ANIMATION.md)
        check(rig.usable(), "the presentation skeleton gives the wire's order: " + rig.problem);
        check(rig.slots.has_value(), "the twenty helper slots are in the skeleton");
        if (!rig.usable() || !rig.slots) return 1;
        // The presentation skeleton's bones (what a Skate 3 skin has joints on), then Skate 2's 21 own bones.
        const std::size_t bones = pres.bone_names.size();
        std::size_t on_wire = 0;
        for (const int wire : rig.wire) on_wire += wire >= 0 ? 1 : 0;
        check(bones == 131 && rig.names.size() == bones + op::wire_extras.size() && on_wire == op::wire_bones, "131 bones and Skate 2's 21 own: every wire bone has one");

        // A skin of every bone: its inverse binds are the bind pose's globals inverted.
        std::vector<op::Mat4> bind_world(bones);
        for (std::size_t b = 0; b < bones; ++b) {
            const auto parent = rig.parents[b];
            const op::Mat4 local = op::local_matrix(rig.bind[b]);
            bind_world[b] = parent >= 0 ? op::mul(bind_world[static_cast<std::size_t>(parent)], local) : local;
        }
        std::vector<op::Mat4> inverse_bind;
        for (const op::Mat4& m : bind_world) inverse_bind.push_back(op::inverse_affine(m));
        const op::SkinBinding skin = op::SkinBinding::make(rig, pres.bone_names, pres.parents, inverse_bind);
        check(skin.matched == bones, "every joint of the skin finds its bone");

        // A pose: every bone turned a little from its bind, the hips and the board moved, the twist and helper bones
        // made from their drivers as TU3 makes them.
        std::vector<anim::Sqt> local = rig.bind;
        for (std::size_t b = 0; b < bones; ++b) {
            const op::Quat turn = op::normalized({0.35f * random_unit(), 0.35f * random_unit(), 0.35f * random_unit(), 1.f});
            const op::Quat q = op::normalized(multiply({local[b].rotation[0], local[b].rotation[1], local[b].rotation[2], local[b].rotation[3]}, turn));
            local[b].rotation = {q.x, q.y, q.z, q.w};
        }
        local[static_cast<std::size_t>(rig.hips)].translation = {0.03f, 0.84f, -0.02f, 1.f};
        local[static_cast<std::size_t>(rig.board)].translation = {0.05f, 0.11f, 0.02f, 1.f};
        viewer::helpers::update(rig.bind, local, *rig.slots, rig.ratios);
        const op::Mat4 root = op::rigid(op::normalized({0.f, 0.6f, 0.f, 0.8f}), 169.7f, 66.1f, -199.1f);
        std::vector<op::Mat4> world(bones), palette(bones);
        for (std::size_t b = 0; b < bones; ++b) {
            const auto parent = rig.parents[b];
            world[b] = op::mul(parent >= 0 ? world[static_cast<std::size_t>(parent)] : root, op::local_matrix(local[b]));
            palette[b] = op::mul(world[b], inverse_bind[b]);
        }
        const op::Mat4 board = world[static_cast<std::size_t>(rig.board)];

        // Each truck's lean in the board's space: its pose on the board against its bind there.
        check(rig.truck[0] >= 0 && rig.truck[1] >= 0 && rig.parents[static_cast<std::size_t>(rig.truck[0])] == rig.board && rig.parents[static_cast<std::size_t>(rig.truck[1])] == rig.board, "the trucks hang off the board");
        check(rig.bind[static_cast<std::size_t>(rig.truck[0])].translation[2] > 0.2f && rig.bind[static_cast<std::size_t>(rig.truck[1])].translation[2] < -0.2f, "the front truck is ahead, the back one behind, as on the drawn board");
        std::array<op::Mat4, 2> trucks{};
        for (std::size_t k = 0; k < 2; ++k) {
            const auto bone = static_cast<std::size_t>(rig.truck[k]);
            trucks[k] = op::mul(op::local_matrix(local[bone]), op::inverse_affine(op::local_matrix(rig.bind[bone])));
        }
        const std::vector<online::Bone> wire = op::to_wire(rig, skin, palette, root, board, trucks);
        check(wire.size() == op::wire_bones, "148 bones on the wire");
        check(std::fabs(wire[1][8] - 0.03f) < 1e-4f && std::fabs(wire[1][9] - 0.84f) < 1e-4f && std::fabs(wire[1][10] + 0.02f) < 1e-4f, "the hips are in the root's space");
        check(std::fabs(wire[25][9] - 0.11f) < 1e-4f, "the board is in the root's space");
        check(wire[127][8] > 0.16f && wire[147][8] > 0.05f, "the bones Skate 3 lacks go at Skate 2's rest pose");

        std::size_t where = 0;
        const op::PuppetPose direct = op::to_puppet(rig, skin, root, wire);
        check(direct.palette.size() == bones, "a puppet palette of the skin's size");
        const float direct_error = worst_difference(direct.palette, palette, &where);
        check(direct_error < 2e-3f, "the palette survives the wire (worst " + std::to_string(direct_error) + " at " + rig.names[where] + ")");
        check(std::fabs(direct.board[12] - board[12]) < 1e-3f && std::fabs(direct.board[13] - board[13]) < 1e-3f, "the board comes back where it was");
        { // a bone sent far from its place is held half a metre from it; the hips and the board go where they are sent
            std::vector<online::Bone> stretched = wire;
            stretched[8][9] += 2000.f;
            stretched[25][9] += 3.f;
            const op::PuppetPose held = op::to_puppet(rig, skin, root, stretched);
            const auto head = static_cast<std::size_t>(rig.find("HEAD"));
            const op::Mat4 now = op::mul(held.palette[head], bind_world[head]);
            const float off = std::hypot(now[12] - world[head][12], now[13] - world[head][13], now[14] - world[head][14]);
            check(off > .4f && off < .6f && std::fabs(held.board[13] - board[13] - 3.f) < 1e-3f, "a stretched neck is held to half a metre (" + std::to_string(off) + " m)");
        }

        check(worst_difference({direct.trucks[0], direct.trucks[1]}, {trucks[0], trucks[1]}, &where) < 2e-3f, "the trucks' lean survives the wire");
        { // the player's own skin has no truck joints: the lean goes out all the same, and level trucks go out at their bind
            op::SkinBinding bare = skin;
            for (const int bone : rig.truck) { bare.joint_bone[static_cast<std::size_t>(bare.bone_joint[static_cast<std::size_t>(bone)])] = -1; bare.bone_joint[static_cast<std::size_t>(bone)] = -1; }
            const op::PuppetPose leaned = op::to_puppet(rig, skin, root, op::to_wire(rig, bare, palette, root, board, trucks));
            const op::PuppetPose level = op::to_puppet(rig, skin, root, op::to_wire(rig, bare, palette, root, board, {op::identity(), op::identity()}));
            check(worst_difference({leaned.trucks[0], leaned.trucks[1]}, {trucks[0], trucks[1]}, &where) < 2e-3f, "a skin without truck joints sends the lean");
            check(worst_difference({level.trucks[0], level.trucks[1]}, {op::identity(), op::identity()}, &where) < 1e-4f, "level trucks (an older build's) come as built");
        }

        { // ==== Bhop online ==== a plugin player goes out as a T-pose: the arms level and out to the sides, the rest at bind
            const std::vector<online::Bone> t = op::tpose_wire(rig);
            check(t.size() == op::wire_bones, "the T-pose has every wire bone");
            const op::PuppetPose tp = op::to_puppet(rig, skin, op::identity(), t);
            check(tp.palette.size() == bones, "the T-pose makes a puppet");
            if (tp.palette.size() == bones) {
                const auto at = [&](std::string_view name) {
                    for (std::size_t b = 0; b < bones; ++b) if (rig.names[b] == name) return op::mul(tp.palette[b], bind_world[b]);
                    return op::identity();
                };
                const op::Mat4 la = at("LEFTARM"), lf = at("LEFTFOREARM"), lh = at("LEFTHAND"), ra = at("RIGHTARM"), rf = at("RIGHTFOREARM"), rh = at("RIGHTHAND");
                const float level = std::max({std::fabs(lf[13] - la[13]), std::fabs(lh[13] - la[13]), std::fabs(rf[13] - ra[13]), std::fabs(rh[13] - ra[13])});
                check(level < 0.01f, "the T-pose's elbows and hands are level with its shoulders (worst " + std::to_string(level) + " m)");
                const float span = std::hypot(lh[12] - rh[12], lh[14] - rh[14]), shoulders = std::hypot(la[12] - ra[12], la[14] - ra[14]);
                check(span > shoulders + 0.9f, "the T-pose's arms reach out to the sides (hands " + std::to_string(span) + " m apart, shoulders " + std::to_string(shoulders) + ")");
                check(std::fabs(t[1][9] - bind_world[static_cast<std::size_t>(rig.hips)][13]) < 1e-3f, "the T-pose stands at the bind's hip height");
                check(tp.board_hidden, "the T-pose's board comes as hidden");
                check(!direct.board_hidden, "a skater's own board is drawn");
            }
        }

        // A Skate 2 skater's skin has joints on Skate 2's own bones (its hair): they follow the wire, as a Skate 2 player sends them.
        {
            const std::size_t all = rig.names.size();
            std::vector<op::Mat4> s2_world(all), s2_inverse;
            for (std::size_t b = 0; b < all; ++b) {
                const auto parent = rig.parents[b];
                const op::Mat4 bone = op::local_matrix(rig.bind[b]);
                s2_world[b] = parent >= 0 ? op::mul(s2_world[static_cast<std::size_t>(parent)], bone) : bone;
            }
            for (const op::Mat4& m : s2_world) s2_inverse.push_back(op::inverse_affine(m));
            const op::SkinBinding s2_skin = op::SkinBinding::make(rig, rig.names, rig.parents, s2_inverse);
            check(s2_skin.matched == all, "a Skate 2 skin's hair joints find Skate 2's bones");
            const int hair = rig.find("BACKHAIR1"), tip = rig.find("BACKHAIR4"), head = rig.find("HEAD");
            check(hair >= 0 && tip >= 0 && head >= 0 && rig.wire[static_cast<std::size_t>(hair)] == 144 && rig.parents[static_cast<std::size_t>(hair)] == rig.find("HEADEND"), "the hair chain hangs off the head's end at its wire index");
            if (hair >= 0 && tip >= 0 && head >= 0) {
                std::vector<online::Bone> swung = wire;
                const op::Quat q = op::normalized(multiply({swung[144][4], swung[144][5], swung[144][6], swung[144][7]}, op::normalized({0.3f, 0.f, 0.f, 1.f})));
                swung[144][4] = q.x; swung[144][5] = q.y; swung[144][6] = q.z; swung[144][7] = q.w;
                const op::PuppetPose rest = op::to_puppet(rig, s2_skin, root, wire), posed = op::to_puppet(rig, s2_skin, root, swung);
                const auto differs = [&](int bone) {
                    float worst = 0.f;
                    for (std::size_t k = 0; k < 16; ++k) worst = std::max(worst, std::fabs(rest.palette[static_cast<std::size_t>(bone)][k] - posed.palette[static_cast<std::size_t>(bone)][k]));
                    return worst;
                };
                check(rest.palette.size() == all && differs(tip) > 1e-3f && differs(hair) > 1e-3f && differs(head) < 1e-6f, "a hair bone posed on the wire swings its chain and nothing else");
            }
        }

        // Through the codec: the quantized frame a server relays (rotations in 1/1024, positions in millimetres).
        online::NetFrame frame;
        frame.tick = 30;
        const op::Quat root_q = op::quat_of(root);
        frame.header[online::ROOT_WORD] = op::float_bits(root_q.x);
        frame.header[online::ROOT_WORD + 1] = op::float_bits(root_q.y);
        frame.header[online::ROOT_WORD + 2] = op::float_bits(root_q.z);
        frame.header[online::ROOT_WORD + 3] = op::float_bits(root_q.w);
        frame.header[online::ROOT_WORD + 4] = op::float_bits(root[12]);
        frame.header[online::ROOT_WORD + 5] = op::float_bits(root[13]);
        frame.header[online::ROOT_WORD + 6] = op::float_bits(root[14]);
        frame.pose = wire;
        online::FrameSender sender;
        online::FrameReceiver receiver;
        const auto run = sender.encode({frame});
        check(run.has_value(), "the frame codes");
        if (run) {
            const auto decoded = receiver.decode(*run);
            check(decoded && decoded->size() == 1, "and decodes");
            if (decoded && decoded->size() == 1) {
                const online::NetFrame back = receiver.complete(decoded->front());
                check(back.pose && back.pose->size() == op::wire_bones, "with its pose");
                const op::Quat q = op::normalized({op::bits_float(back.header[online::ROOT_WORD]), op::bits_float(back.header[online::ROOT_WORD + 1]), op::bits_float(back.header[online::ROOT_WORD + 2]),
                                                   op::bits_float(back.header[online::ROOT_WORD + 3])});
                const op::Mat4 back_root = op::rigid(q, op::bits_float(back.header[online::ROOT_WORD + 4]), op::bits_float(back.header[online::ROOT_WORD + 5]), op::bits_float(back.header[online::ROOT_WORD + 6]));
                if (back.pose) {
                    const op::PuppetPose relayed = op::to_puppet(rig, skin, back_root, *back.pose);
                    const float relayed_error = worst_difference(relayed.palette, palette, &where);
                    // A fingertip is some twenty bones from the hips, each rotation a thousandth off at most.
                    check(relayed_error < 0.05f, "the palette survives the codec (worst " + std::to_string(relayed_error) + " at " + rig.names[where] + ")");
                    std::cout << "online_play_tests: wire error " << direct_error << ", through the codec " << relayed_error << " (" << run->payload.size() << " bytes)\n";
                }
            }
        }
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << "\n";
        return 1;
    }
    if (failures == 0) std::cout << "online_play_tests: all passed\n";
    return failures == 0 ? 0 : 1;
}
