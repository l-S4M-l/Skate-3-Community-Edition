// Pause menu (crossbar) tests: APT colour transforms, localizer formatting, the RX2 UI
// texture row pitch, and, when the user's extracted front end and TU3 image are present,
// the whole core_menu open / navigate / close flow driven through the retail movies.
#include "skate3/assets/crossbar_menu.hpp"
#include "skate3/assets/challenge_map.hpp"
#include "skate3/assets/apt_script.hpp"
#include "skate3/assets/save_indicator.hpp"
#include <array>
#include <functional>
#include <cstdlib>
#include "skate3/assets/retail_frontend_files.hpp"
#include "skate3/assets/rx2_ui_textures.hpp"
#include "skate3/assets/rx2_world.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

using namespace skate3::assets;

namespace {
unsigned checks = 0;
void require(bool condition, const char* label) { ++checks; if (!condition) throw std::runtime_error(label); }
bool near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

std::vector<std::uint8_t> read(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + p.string());
    return {std::istreambuf_iterator<char>(f), {}};
}

void test_fe_blur() {
    FeBlur blur;
    blur.request(true, true);
    blur.update();
    require(blur.enabled && near(blur.radius[0], 0.8f, 1e-6f) && blur.tint[0] == 240, "first FE blur update: +0.8 radius, -15 tint");
    for (int i = 0; i < 20; ++i) blur.update();
    require(blur.radius[0] == 8.f && blur.tint[0] == 90 && blur.tint[1] == 85 && blur.tint[2] == 81, "FE blur rests at 8 / 90,85,81");
    blur.dark = true;
    for (int i = 0; i < 10; ++i) blur.update();
    require(blur.tint[0] == 30 && blur.tint[2] == 30, "dark FE blur floor 30");
    blur.request(false, false);
    for (int i = 0; i < 20; ++i) blur.update();
    require(!blur.enabled && blur.radius[1] == 0.f && blur.tint[1] == 255, "released FE blur returns to rest and disables");
}

void test_colour_and_format() {
    const auto c = AptColourTransform::from_words(0x19ffffffu, 0);
    require(near(c.mul[3], 25.f / 255.f, 1e-6f) && c.mul[0] == 1.f, "ARGB placement scale: alpha in the top byte");
    const auto inner = AptColourTransform::from_words(0x80ffffffu, 0);
    require(near(c.then(inner).mul[3], (25.f / 255.f) * (128.f / 255.f), 1e-6f), "nested colour transforms multiply");
    // TU3 sub_825D4138: bias bytes are unsigned /255 (trickdisplay2 SKETCHY red 00C71313 must not go negative).
    const auto red = AptColourTransform::from_words(0xff000000u, 0x00c71313u);
    require(near(red.add[0], 199.f / 255.f, 1e-6f) && near(red.add[1], 19.f / 255.f, 1e-6f) && red.add[3] == 0.f,
            "ARGB placement bias: unsigned bytes");
    require(format_number(-5220) == u"-5,220" && format_number(1234567) == u"1,234,567" && format_number(7) == u"7",
            "GetLocalizedFormatNumberString grouping");
    const std::u16string args[2] = {u"4", u"7"};
    require(format_custom(u"Board Sales Milestone {0:d}/{1:d}", args) == u"Board Sales Milestone 4/7", "FormatStringCustom");
}

std::shared_ptr<AptMovieContext> movie(const std::filesystem::path& authored, const std::string& key,
                                       std::vector<SkateTexture>& textures, const std::map<std::string, AptFontBinding>& fonts,
                                       const AptLocalization* loc, std::map<std::string, std::shared_ptr<AptMovieContext>>& cache) {
    if (auto it = cache.find(key); it != cache.end()) return it->second;
    auto base = authored / key;
    auto ext = [&](const char* e) { auto p = base; p += e; return p; };
    if (!std::filesystem::exists(ext(".apt"))) return {};
    auto ctx = std::make_shared<AptMovieContext>();
    ctx->asset = std::make_shared<AptAsset>(parse_apt(read(ext(".apt")), read(ext(".const")), ext(".apt").string()));
    ctx->geometry = std::make_shared<AptGeometry>(std::filesystem::exists(ext(".geo")) ? parse_apt_geo(read(ext(".geo"))) : AptGeometry{});
    ctx->fonts = fonts;
    ctx->fallback_font = "Futura Std Medium";
    ctx->localization = loc;
    cache[key] = ctx;
    if (std::filesystem::exists(ext(".rx2"))) {
        const auto bytes = read(ext(".rx2"));
        const auto rx2 = parse_rx2(bytes, ext(".rx2").string());
        auto decoded = decode_rx2_ui_textures(bytes, ext(".rx2").string());
        for (std::size_t i = 0; i < rx2.textures.size(); ++i) {
            const auto& name = rx2.textures[i].name;
            const auto stem = name.substr(name.find_last_of("/\\") + 1);
            ctx->texture_slots[std::stoi(stem.substr(0, stem.find('.')))] = {static_cast<std::uint32_t>(textures.size() + i), rx2.textures[i].width, rx2.textures[i].height};
        }
        textures.insert(textures.end(), decoded.begin(), decoded.end());
    }
    for (const auto& imp : ctx->asset->imports) {
        auto child = movie(authored, imp.file, textures, fonts, loc, cache);
        if (!child) continue;
        for (const auto& e : child->asset->exports)
            if (e.name == imp.name) { ctx->imports[imp.character_id] = {child, e.character_id}; break; }
    }
    return ctx;
}

// ==== plugins ==== a mod's line under Learn > On Screen Help (kind 4): after the game's own two, saying what A does next
void test_help_mods() {
    CrossbarTables tables;
    tables.categories.push_back({"Learn", "##Learn", "learn"});
    tables.items.push_back({"OnScreenHelp", "##On Screen Help", "help", "##", 4});
    tables.modes.push_back({"FreePlay", "##Free Play", 1, {{"Learn", {"OnScreenHelp"}}}});
    tables.items.push_back({"TrickGuide", "##Trick Guide", "guide", "##", -1});
    tables.modes.push_back({"#Party Play", "##Party Play", 1, {{"Learn", {"TrickGuide"}}}});
    tables.sub_option_labels.resize(5);
    tables.sub_option_helpers.resize(5);
    tables.sub_option_labels[4] = {"##Trick Analyzer On", "##Manual Meter On", "", "", "", ""};
    CrossbarMenuModel model(tables, nullptr, "FreePlay");
    require(model.sub_option_kind() == 4 && model.num_sub_options() == 2 && !model.help_mod(0) && !model.help_mod(2), "On Screen Help without mods: the game's two lines");
    model.facts.help_mods = {{"example-help", "Example Help", false}};
    require(model.num_sub_options() == 3 && !model.help_mod(1) && model.help_mod(2) && model.help_mod(2)->id == "example-help" && !model.help_mod(3) &&
            model.sub_option_name(1) == u"Manual Meter On" && model.sub_option_name(2) == u"Example Help On", "a mod's line is under the game's two");
    model.facts.help_mods[0].on = true;
    require(model.sub_option_name(2) == u"Example Help Off", "a mod that is on: its line turns it off");
    model.open_sub_options();
    require(model.move_sub_option(-1) && model.sub_option() == 2 && model.option_helper_description() == u"Turn the Example Help off", "up from the first line wraps to the mod's");
    model.facts.help_mods.resize(9, {"x", "X", false});
    require(model.num_sub_options() == 5 && !model.help_mod(5), "no more lines than the menu's picker holds");
    // "#Party Play": TU3's Learn column is the Trick Guide alone; with a mod that has a line, On Screen Help is under it
    CrossbarMenuModel party(tables, nullptr, "#Party Play");
    require(party.num_options(0) == 1, "#Party Play without mods: the Trick Guide alone, as TU3");
    party.facts.help_mods = {{"example-help", "Example Help", true}};
    require(party.num_options(0) == 2 && party.option_item(1, 0)->name == "OnScreenHelp" && party.item_enabled(1, 0), "#Party Play with a mod's line: On Screen Help under the Trick Guide");
    party.move_option(1);
    require(party.sub_option_kind() == 4 && party.help_mod(2) && party.sub_option_name(2) == u"Example Help Off", "and the mod's switch in it");
    model.facts.help_mods.resize(1);
    require(model.num_options(0) == 1, "a column that has On Screen Help keeps one");
}

// ==== close game ==== Options > Close Game: right under Check for Updates (TU3's SignIn row) in every mode that has it, and what it asks
void test_close_game_row() {
    CrossbarTables tables;
    tables.categories = {{"Multiplayer", "##Online", "multiplayer"}, {"Options", "##Options", "options"}, {"SinglePlayer", "##Main", "singleplayer"}};
    for (const char* name : {"GameSettings", "MusicPlayer", "Extras", "SignIn", "RestartChallenge", "PlayerList", "QuitSession"})
        tables.items.push_back({name, std::string("##") + name, "settings", "##", -1});
    tables.items.push_back({"ExitPartyPlay", "##Exit Party Play", "quit", "##", -1});
    const CrossbarTab options{"Options", {"GameSettings", "MusicPlayer", "Extras", "SignIn"}};
    tables.modes.push_back({"Career", "##Career", 8, {options}});
    tables.modes.push_back({"#Party Play", "##Party Play", 3, {{"SinglePlayer", {"RestartChallenge", "ExitPartyPlay"}}, {"Options", {"GameSettings", "SignIn"}}}});
    tables.modes.push_back({"ONLINE_FREESKATE", "##Online Freeskate", 8, {{"Multiplayer", {"PlayerList", "QuitSession"}}, options}, 0, {{"PlayerList", "QuitSession"}}});
    tables.modes.push_back({"SKATE_CHALLENGE", "##Skate Challenge", 3, {{"Options", {"GameSettings", "MusicPlayer"}}}});
    for (const bool mods : {false, true})
        for (const auto& mode : tables.modes) {
            CrossbarMenuModel model(tables, nullptr, mode.key);
            model.facts.mods_available = mods;
            int found = 0;
            for (int tab = 0; tab < model.num_menus(); ++tab)
                for (int row = 0; row < model.num_options(tab); ++row) {
                    if (model.option_item(row, tab)->name != "CloseGame") continue;
                    ++found;
                    require(row > 0 && model.option_item(row - 1, tab)->name == "SignIn" && model.option_name(row - 1, tab) == u"Check for Updates",
                            "Close Game is right under Check for Updates");
                    require(row == model.num_options(tab) - 1 && row < 8, "Close Game is the column's last row, within the eight the movie draws");
                    require(model.option_name(row, tab) == u"Close Game" && model.option_item(row, tab)->icon == "quit" && model.item_enabled(row, tab),
                            "the row reads Close Game, has the quit icon and can be picked");
                }
            require(found == (mode.key == "SKATE_CHALLENGE" ? 0 : 1), "one Close Game row where there is a Check for Updates row, none elsewhere");
        }
    CrossbarMenuModel model(tables, nullptr, "Career");
    model.move_option(-1);
    require(model.current_item()->name == "CloseGame" && model.sub_option_kind() < 0 && model.option_helper_description() == u"Save your progress and close the game",
            "up from the first row is Close Game, and its line says that it saves");
    require(model.close_game_question() == "#Are you sure you want to close the game?", "in free skate the question is the question alone");
    require(CrossbarMenuModel(tables, nullptr, "#Party Play").close_game_question().ends_with(" The Party Play game ends."), "in Party Play too");
    require(CrossbarMenuModel(tables, nullptr, "ONLINE_FREESKATE").close_game_question().ends_with(" You will leave the online session."), "and online");
}

// ==== plain words ==== a string table as the game's files hold one (chunks 0x39000 / 0x39001; plain ASCII needs no histogram)
AptLocalization string_table(const std::vector<std::pair<std::string, std::string>>& strings) {
    std::vector<std::uint8_t> records, texts, category;
    const auto word = [](std::vector<std::uint8_t>& to, std::uint32_t v) { for (int i = 0; i < 4; ++i) to.push_back(static_cast<std::uint8_t>(v >> (8 * i))); };
    for (const auto& [id, text] : strings) {
        std::uint32_t hash = 0xffffffffu;
        for (const char c : id) hash = hash * 33u + static_cast<unsigned char>(c);
        word(records, hash);
        word(records, static_cast<std::uint32_t>(texts.size()));
        for (const char c : text) texts.push_back(static_cast<std::uint8_t>(c));
        texts.push_back(0);
    }
    word(category, 0x39000u);
    word(category, static_cast<std::uint32_t>(12 + records.size() + texts.size()));
    word(category, static_cast<std::uint32_t>(strings.size()));
    word(category, 12);
    word(category, static_cast<std::uint32_t>(12 + records.size()));
    category.insert(category.end(), records.begin(), records.end());
    category.insert(category.end(), texts.begin(), texts.end());
    return AptLocalization::parse(category, std::vector<std::uint8_t>{0x01, 0x90, 0x03, 0x00, 4, 0, 0, 0, 0, 0, 0, 0});
}

// The port's words win over the tables', in the language's own text where the game has one; every other text stays the game's
void test_plain_words() {
    const std::vector<std::pair<std::string, std::string>> strings{
        {"ID_CROSSBAR_MULTIPLAYER", "Xbox LIVE"}, {"ID_COMMON_ONLINE", "En ligne"}, {"ID_CROSSBAR_XBOX_PARTY_INVITE", "Xbox LIVE Party"},
        {"ID_LEADERBOARD_HEADER_SKATER", "Gamertag"}, {"ID_LEADERBOARD_NAME_HEADER", "Nom"}, {"ID_CROSSBAR_SINGLE_PLAYER", "Principal"},
        {"MC_AUTOSAVE_WARNING2_PS3", "La console Xbox 360 salva da sola."}};
    const auto text = [](const AptLocalization& t, std::string_view id) { return t.find(id).value_or(u"?"); };
    auto table = string_table(strings);
    require(text(table, "ID_CROSSBAR_MULTIPLAYER") == u"Xbox LIVE" && text(table, "ID_CROSSBAR_SINGLE_PLAYER") == u"Principal", "the made-up table reads as the game's do");
    table.use_plain_words("english");
    require(text(table, "ID_CROSSBAR_MULTIPLAYER") == u"Online" && text(table, "ID_CROSSBAR_XBOX_PARTY_INVITE") == u"Online Party" && text(table, "ID_LEADERBOARD_HEADER_SKATER") == u"Name",
            "English: the port's words");
    require(text(table, "ID_CROSSBAR_SINGLE_PLAYER") == u"Principal" && !table.find("ID_NOT_THERE"), "every other text is the game's, an unknown id still unknown");
    table = string_table(strings);
    table.use_plain_words("french");
    require(text(table, "ID_CROSSBAR_MULTIPLAYER") == u"En ligne" && text(table, "ID_LEADERBOARD_HEADER_SKATER") == u"Nom", "another language: the game's own text that says it");
    require(text(table, "ID_ONLINE_HUB_VIEW_GAMERCARD") == u"View Profile", "else the port's words");
    require(text(table, "ID_CROSSBAR_XBOX_PARTY_INVITE") == u"Groupe d\u2019amis", "French: the party row keeps its own name");
    require(text(table, "MC_AUTOSAVE_WARNING2_PS3") == u"La console salva da sola.", "a console named in passing goes, the sentence stays");

    // The user's own game files: no string of any language the game offers names the console or its service once the words are in
    const std::filesystem::path big = std::filesystem::path(SKATE3_GAME_DATA_DIR) / "big";
    if (std::string(SKATE3_GAME_DATA_DIR).empty() || !std::filesystem::exists(big / "miscboot.big")) {
        std::cout << "SKIP the retail string tables' wording (SKATE3_GAME_DATA_DIR not set or no miscboot.big)\n";
        return;
    }
    const RetailFrontendFiles files(big);
    std::vector<std::string> ids; // the "labels" language: every string's text is its own id, plain ASCII
    {
        const auto labels = files.language("labels").first;
        const auto word = [&](std::size_t at) { return std::uint32_t{labels.at(at)} | std::uint32_t{labels.at(at + 1)} << 8 | std::uint32_t{labels.at(at + 2)} << 16 | std::uint32_t{labels.at(at + 3)} << 24; };
        const std::size_t count = word(8), records = 8 + word(12), texts = 8 + word(16);
        for (std::size_t i = 0; i < count; ++i) {
            std::string id;
            for (std::size_t at = texts + word(records + i * 8 + 4); labels.at(at); ++at) id.push_back(static_cast<char>(labels[at]));
            ids.push_back(std::move(id));
        }
    }
    require(ids.size() > 13000, "the game's string ids are read");
    for (const char* language : {"english", "french", "italian", "german", "spanish", "dutch"}) { // the boot's language screen
        const auto [category, histogram] = files.language(language);
        auto retail = AptLocalization::parse(category, histogram);
        const auto named = [&] {
            std::vector<std::string> out;
            for (const auto& id : ids) {
                if (id == "ID_CAC_PART_SHORTSLEEVE_POLO_SHIRT_MALE_SHORTSLEEVE_POLO_SHIRT_HMAT_39") continue; // "Gamer", a polo shirt
                const auto shown = text(retail, id);
                std::u16string lower = shown;
                for (auto& c : lower) if (c >= u'A' && c <= u'Z') c = static_cast<char16_t>(c - u'A' + u'a');
                const auto letter = [&](std::size_t at) { return at < shown.size() && ((shown[at] >= u'A' && shown[at] <= u'Z') || (shown[at] >= u'a' && shown[at] <= u'z')); };
                const auto live = shown.find(u"LIVE"); // the service, not a word it is part of
                if (lower.find(u"xbox") != std::u16string::npos || lower.find(u"gamer") != std::u16string::npos || lower.find(u"microsoft") != std::u16string::npos ||
                    (live != std::u16string::npos && !(live && letter(live - 1)) && !letter(live + 4)))
                    out.push_back(id);
            }
            return out;
        };
        const auto before = named().size();
        retail.use_plain_words(language);
        const auto left = named();
        for (const auto& id : left) std::cout << "  " << language << ' ' << id << " still names it\n";
        std::cout << "plain words " << language << ": " << before << " of " << ids.size() << " strings named the console or its service, " << left.size() << " do now\n";
        require(before > 60 && left.empty(), "no string names the Xbox or its online service");
        require(text(retail, "ID_CROSSBAR_PARTY_INVITE_HELPER_TEXT") == (std::string_view(language) == "english" ? u"Not available yet" : text(retail, "ID_ONLINE_HUB_UNAVAILABLE_TITLE")),
                "the greyed party row says in the player's language that there is nothing behind it");
        require(text(retail, "ID_CROSSBAR_MULTIPLAYER") == text(retail, "ID_COMMON_ONLINE") && text(retail, "ID_CROSSBAR_MULTIPLAYER") != u"?", "the tab next to Main reads Online, in the game's own translation");
    }
}

// ==== party row ==== the Online tab's Online Party row: listed and greyed, never opened
void test_party_row() {
    CrossbarTables tables;
    tables.categories.push_back({"Multiplayer", "ID_CROSSBAR_MULTIPLAYER", "multiplayer"});
    tables.items.push_back({"Contacts", "ID_CROSSBAR_CONTACTS", "contacts", "##", 1});
    tables.items.push_back({"XBLPartyInvite", "ID_CROSSBAR_XBOX_PARTY_INVITE", "partyinvite", "ID_CROSSBAR_PARTY_INVITE_HELPER_TEXT", 6});
    tables.modes.push_back({"Career", "##Career", 8, {{"Multiplayer", {"Contacts", "XBLPartyInvite"}}}});
    auto words = string_table({{"ID_CROSSBAR_MULTIPLAYER", "Xbox LIVE"}, {"ID_CROSSBAR_CONTACTS", "Contacts"}, {"ID_CROSSBAR_XBOX_PARTY_INVITE", "Xbox LIVE Party"},
                               {"ID_CROSSBAR_PARTY_INVITE_HELPER_TEXT", "Access Xbox LIVE Party Options"}});
    words.use_plain_words("english");
    CrossbarMenuModel model(tables, &words, "Career");
    require(model.menu_name(0) == u"Online" && model.num_options(0) == 2 && model.option_name(1, 0) == u"Online Party", "the tab reads Online, its party row Online Party");
    require(!model.item_enabled(1, 0) && model.item_enabled(0, 0), "the party row is greyed, the row above it is not");
    model.move_option(1);
    require(model.option_helper_description() == u"Not available yet", "the greyed row's help line says so");
}

void test_retail_flow() {
    const std::filesystem::path ui = SKATE3_RETAIL_UI_DIR, image = SKATE3_TU3_IMAGE;
    const auto authored = ui / "authored";
    if (!std::filesystem::exists(authored / "source/screens/main/core_menu.apt") || !std::filesystem::exists(image)) {
        std::cout << "SKIP crossbar retail flow (extracted front end or TU3 image not present)\n";
        return;
    }
    // Untiled UI textures use the fetch-constant pitch: the map icon (88) has pixels in block row 3.
    {
        const auto bytes = read(ui / "core_menu.rx2");
        const auto textures = decode_rx2_ui_textures(bytes, "core_menu.rx2");
        const auto it = std::find_if(textures.begin(), textures.end(), [](const auto& t) { return t.name.ends_with("\\88.Texture"); });
        require(it != textures.end() && it->width == 64, "core_menu icon 88 decoded");
        bool row_three = false;
        for (std::uint32_t x = 0; x < 64; ++x) row_three |= it->rgba[(13u * 64u + x) * 4u + 3u] > 128;
        require(row_three, "icon block row 3 is not the empty padding half");
    }
    const auto tables = CrossbarTables::extract(read(image), 0x82000000u);
    // Optional reproducible audit of every executable-defined mode/row. Keep
    // original labels and addresses in private output, never a checked-in dump.
    std::string requested_audit;
#if defined(_MSC_VER)
    char* audit_env=nullptr;std::size_t audit_size=0;
    if(_dupenv_s(&audit_env,&audit_size,"SKATE3_MENU_AUDIT_OUT")==0&&audit_env)requested_audit=audit_env;
    std::free(audit_env);
#else
    if(const auto* value=std::getenv("SKATE3_MENU_AUDIT_OUT"))requested_audit=value;
#endif
    if(!requested_audit.empty()){
        const auto target=std::filesystem::absolute(requested_audit);bool private_output=false;
        for(const auto& part:target)if(part=="private")private_output=true;
        require(private_output,"native menu audit must remain private");std::filesystem::create_directories(target.parent_path());
        std::ofstream audit(target);require(bool(audit),"native menu audit output writable");
        audit<<"mode\tcategory\trow\titem\tsub_option_kind\tmode_vtable\n";
        for(const auto& mode:tables.modes)for(const auto& tab:mode.tabs)for(std::size_t row=0;row<tab.items.size();++row){
            const auto* item=tables.item(tab.items[row]);require(item!=nullptr,"all mode rows resolve original items");
            audit<<mode.key<<'\t'<<tab.category<<'\t'<<row<<'\t'<<item->name<<'\t'<<item->sub_option_kind<<'\t'<<mode.vtable<<'\n';
        }
    }
    const auto* career = tables.mode("Career");
    require(career && career->tabs.size() == 5, "TU3 Career mode has five tabs");
    require(career->tabs[0].items == std::vector<std::string>{"ChallengeMap", "MyCareerTeam", "SkateProfileOffline", "SkateWith",
                                                             "SkateFeed", "SoloFreeskate", "PartyPlay"},
            "TU3 Career > Main rows");

    std::unique_ptr<AptLocalization> loc;
    if (std::filesystem::exists(ui / "english-global.bin"))
        loc = std::make_unique<AptLocalization>(AptLocalization::parse(read(ui / "english-global.bin"), read(ui / "english-histogram.bin")));
    std::map<std::string, AptFontBinding> fonts;
    if (std::filesystem::exists(ui / "futuraheavy.bmpFont"))
        fonts["Futura Std Medium"] = {parse_apt_bitmap_font(read(ui / "futuraheavy.bmpFont")), {0, 512, 512}};
    std::vector<SkateTexture> textures;
    std::map<std::string, std::shared_ptr<AptMovieContext>> cache;
    const auto core = movie(authored, "source/screens/main/core_menu", textures, fonts, loc.get(), cache);
    const auto dimmer = movie(authored, "source/screens/main/dimmer", textures, fonts, loc.get(), cache);
    // A greyed park row must not dispatch or play a successful select cue.
    CrossbarMenuModel park_model(tables,loc.get(),"FreePlayPark");
    bool found_disabled=false;
    for(int tab=0;tab<park_model.num_menus()&&!found_disabled;++tab){
        for(int row=0;row<park_model.num_options(park_model.current_menu_index());++row){
            if(!park_model.item_enabled(park_model.current_option_index(),park_model.current_menu_index())){found_disabled=true;break;}
            park_model.move_option(1);
        }
        if(!found_disabled)park_model.move_menu(1);
    }
    require(found_disabled,"original park menu exposes a disabled row");
    { // ==== PB Leaderboard ==== the PBs row: "#Party Play"'s challenge column right above Exit Party Play, the online Multiplayer column
      // under the Player List, only while the mod is on (facts.pbs_available)
        const auto rows_of=[](CrossbarMenuModel& m,int tab){std::vector<std::string> out;for(int r=0;r<m.num_options(tab);++r)out.push_back(m.option_item(r,tab)->name);return out;};
        const auto tab_with=[&](CrossbarMenuModel& m,const std::string& row)->int{
            for(int t=0;t<m.num_menus();++t){const auto rows=rows_of(m,t);if(std::find(rows.begin(),rows.end(),row)!=rows.end())return t;}
            return -1;};
        if(tables.mode("#Party Play")){
            CrossbarMenuModel party(tables,loc.get(),"#Party Play");
            require(tab_with(party,"PBs")<0,"#Party Play: no PBs row while the PB Leaderboard is off");
            party.facts.pbs_available=true;
            const int t=tab_with(party,"ExitPartyPlay");
            require(t>=0,"#Party Play has its Exit Party Play row");
            const auto rows=rows_of(party,t);const auto exit=std::find(rows.begin(),rows.end(),std::string("ExitPartyPlay"));
            require(exit!=rows.begin()&&*(exit-1)=="PBs","#Party Play: PBs right above Exit Party Play");
        }
        for(const char* key:{"ONLINE_FREESKATE","ONLINE_CHALLENGE"})if(tables.mode(key)){
            CrossbarMenuModel online(tables,loc.get(),key);online.facts.pbs_available=true;
            for(const bool round:{false,true}){
                online.facts.online_round=round;
                const int t=tab_with(online,"PBs");
                require(t>=0,"online: a PBs row in the lobby and in a round");
                const auto rows=rows_of(online,t);
                const auto pbs=std::find(rows.begin(),rows.end(),std::string("PBs")),list=std::find(rows.begin(),rows.end(),std::string("PlayerList"));
                require(list==rows.end()||pbs==list+1,"online: PBs under the Player List");
            }
            // ==== tournament ==== its row first and no Start Challenge, in the lobby and in a match; the host's list fits the movie's eight
            require(tab_with(online,"Tournament")<0,"online: no Tournament row in any other game");
            online.facts.tournament=online.facts.online_host=true;
            for(const bool round:{false,true}){
                online.facts.online_round=online.facts.online_leave=round;
                const int t=tab_with(online,"Tournament");
                require(t>=0,"a tournament: its row in the lobby and in a match");
                const auto rows=rows_of(online,t);
                require(rows.front()=="Tournament"&&rows.size()<=8&&rows.back()=="QuitSession","a tournament: its row leads, Quit Session is shown");
                require(std::find(rows.begin(),rows.end(),std::string("OnlineStartChallenge"))==rows.end(),"a tournament: the server starts its matches");
            }
        }
        // ==== team mode ==== TU3's Switch Team right under the Player List (and PBs) in a team challenge's lobby, the host's and a guest's; none
        // in a round, a team lobby or any other game; both modes have a title of their own for teams
        for(const char* key:{"ONLINE_FREESKATE","ONLINE_CHALLENGE"})if(tables.mode(key)){
            CrossbarMenuModel online(tables,loc.get(),key);
            const bool challenge=std::string_view(key)=="ONLINE_CHALLENGE";
            const auto plain=online.mode_title();
            require(tab_with(online,"SwitchTeam")<0,"online: no Switch Team row outside a team game");
            for(const bool host:{false,true}){
                online.facts.online_host=host;online.facts.online_round=false;online.facts.online_team=true;
                const int t=tab_with(online,"SwitchTeam");
                require((t>=0)==challenge,"team mode: Switch Team in a team challenge's lobby alone");
                require(online.mode_title()==online.localize(challenge?"ID_CROSSBAR_ONLINE_TEAM_CHALLENGE_MODE_TITLE":"ID_CROSSBAR_ONLINE_TEAM_FREESKATE_MODE_TITLE")&&online.mode_title()!=plain,
                        "team mode: the mode's team title");
                if(t<0)continue;
                const auto rows=rows_of(online,t);
                const auto at=std::find(rows.begin(),rows.end(),std::string("SwitchTeam"));
                require(at!=rows.begin()&&*(at-1)=="PlayerList","team mode: Switch Team under the Player List");
                require(online.item_enabled(static_cast<int>(at-rows.begin()),t)&&online.option_name(static_cast<int>(at-rows.begin()),t)==online.localize("ID_ONLINE_HUB_SWITCH_TEAM"),"team mode: the row reads Switch Team");
                require((rows.front()=="OnlineStartChallenge")==host&&(std::find(rows.begin(),rows.end(),std::string("HostOptions"))!=rows.end())==host,"team mode: the host's rows are the host's");
                require(std::find(rows.begin(),rows.end(),std::string("QuitSession"))-rows.begin()<8,"team mode: Quit Session is shown");
                online.facts.online_round=true;
                require(tab_with(online,"SwitchTeam")<0,"team mode: no Switch Team in a round");
            }
            std::cout<<"crossbar "<<key<<": the team rows and title\n";
        }
        // ==== online 0.3.7 ==== Enter Challenge: the Multiplayer column's first row (above End Challenge and PBs) while the game offers
        // it, with Start Challenge's icon, the quit row still within the movie's eight rows; no such row otherwise
        for(const char* key:{"ONLINE_FREESKATE","ONLINE_CHALLENGE"})if(tables.mode(key)){
            CrossbarMenuModel online(tables,loc.get(),key);
            require(tab_with(online,"EnterChallenge")<0,"online: no Enter Challenge row unless the game offers it");
            for(const bool host:{false,true})for(const bool end:{false,true})for(const bool pbs:{false,true}){
                online.facts.online_host=host;online.facts.online_end=end;online.facts.pbs_available=pbs;online.facts.online_enter=true;
                const int t=tab_with(online,"EnterChallenge");
                require(t>=0,"online: an Enter Challenge row while the game offers it");
                const auto rows=rows_of(online,t);
                require(rows.front()=="EnterChallenge"&&std::count(rows.begin(),rows.end(),std::string("EnterChallenge"))==1,"online: Enter Challenge is the column's first row, once");
                require(!end||(rows.size()>1&&rows[1]=="EndChallenge"),"online: End Challenge right under Enter Challenge");
                require(online.item_enabled(0,t)&&online.option_name(0,t)==u"Enter Challenge","online: the Enter Challenge row reads so and can be picked");
                if(const auto* start=tables.item("OnlineStartChallenge"))require(online.option_item(0,t)->icon==start->icon,"online: Enter Challenge has Start Challenge's icon");
                const auto quit=std::find_if(rows.rbegin(),rows.rend(),[](const std::string& n){return n=="QuitSession"||n=="LeaveChallenge";});
                require(quit==rows.rend()||static_cast<std::size_t>(rows.rend()-quit-1)<8,"online: the quit row is within the movie's eight rows under Enter Challenge");
                online.facts.online_enter=false;
                require(tab_with(online,"EnterChallenge")<0,"online: the Enter Challenge row goes with the offer");
            }
            std::cout<<"crossbar "<<key<<": Enter Challenge leads the Multiplayer column while offered\n";
        }
        // ==== challenge proposals ==== Host Actions' lines (kind 2): TU3's Allow / Disable Challenge Proposals first while the game's
        // server has proposals (the line reads what A does next), then the privacy line, Custom Physics (a server with it), the lobby code; the lines' indices
        // are the facts' (the host's sub_option_selected reads the same)
        for(const char* key:{"ONLINE_FREESKATE","ONLINE_CHALLENGE"})if(tables.mode(key)){
            CrossbarMenuModel online(tables,loc.get(),key);online.facts.online_host=true;
            const int t=tab_with(online,"HostOptions");
            require(t>=0,"online: the host has a Host Actions row");
            for(const int step:{1,-1})for(int i=0;i<online.num_menus()&&online.current_menu_index()!=t;++i)online.move_menu(step);
            for(const int step:{1,-1})for(int i=0;i<online.num_options(t)&&!(online.current_item()&&online.current_item()->name=="HostOptions");++i)online.move_option(step);
            require(online.current_item()&&online.current_item()->name=="HostOptions"&&online.sub_option_kind()==2,"online: Host Actions has the host options (kind 2)");
            require(online.facts.online_proposals_row()==-1&&online.facts.online_privacy_row()==0&&online.facts.online_code_row()==-1,"online: without proposals or a code Host Actions is the privacy line");
            require(online.num_sub_options()==1&&online.sub_option_name(0)==online.localize("ID_ONLINE_HUB_MAKE_PRIVATE_SLOT"),"online: the privacy line alone on a server without proposals");
            online.facts.online_proposals=1;
            require(online.num_sub_options()==2&&online.sub_option_name(0)==online.localize("ID_CROSSBAR_DENY_PROPOSALS")&&online.sub_option_name(1)==online.localize("ID_ONLINE_HUB_MAKE_PRIVATE_SLOT"),
                    "online: proposals allowed: Disable Challenge Proposals, then the privacy line");
            online.facts.online_proposals=2;online.facts.online_private=true;online.facts.online_code=123456;
            require(online.facts.online_proposals_row()==0&&online.facts.online_privacy_row()==1&&online.facts.online_code_row()==2,"online: proposals, privacy, lobby code in that order");
            require(online.num_sub_options()==3&&online.sub_option_name(0)==online.localize("ID_CROSSBAR_ALLOW_PROPOSALS")&&online.sub_option_name(1)==online.localize("ID_ONLINE_HUB_MAKE_PUBLIC_SLOT")
                    &&online.sub_option_name(2).find(u"123456")!=std::u16string::npos,"online: proposals off: Allow Challenge Proposals, Make Session Public, the lobby code");
            require(!online.sub_option_name(0).empty()&&online.sub_option_name(0)!=online.sub_option_name(1),"online: the proposals line has a label of its own");
            online.facts.online_proposals=0;
            require(online.facts.online_privacy_row()==0&&online.facts.online_code_row()==1&&online.num_sub_options()==2&&online.sub_option_name(1).find(u"123456")!=std::u16string::npos,
                    "online: without proposals the lobby code is the second line, as before");
            online.facts.online_custom_physics=0; // ==== custom physics ==== under the privacy line, with the proposals line and without
            require(online.facts.online_physics_row()==1&&online.facts.online_code_row()==2&&online.num_sub_options()==3&&online.sub_option_name(1)==u"Allow Custom Physics"
                    &&online.sub_option_name(2).find(u"123456")!=std::u16string::npos,"online: privacy, Custom Physics, the lobby code");
            online.facts.online_proposals=1;online.facts.online_custom_physics=1;
            require(online.facts.online_proposals_row()==0&&online.facts.online_privacy_row()==1&&online.facts.online_physics_row()==2&&online.facts.online_code_row()==3
                    &&online.num_sub_options()==4&&online.sub_option_name(0)==online.localize("ID_CROSSBAR_DENY_PROPOSALS")&&online.sub_option_name(1)==online.localize("ID_ONLINE_HUB_MAKE_PUBLIC_SLOT")
                    &&online.sub_option_name(2)==u"Disable Custom Physics"&&online.sub_option_name(3).find(u"123456")!=std::u16string::npos,
                    "online: proposals, privacy, Custom Physics, the lobby code");
            require(online.facts.online_tournament_row()==-1,"online: no Start a Tournament unless the game offers it");
            online.facts.tournament_offered=true; // ==== tournament ==== the last line, whatever is above it
            require(online.facts.online_tournament_row()==4&&online.num_sub_options()==5&&online.sub_option_name(4)==u"Start a Tournament"&&online.sub_option_name(3).find(u"123456")!=std::u16string::npos,
                    "online: Start a Tournament under the lobby code");
            online.facts.online_proposals=0;online.facts.online_custom_physics=-1;online.facts.online_code=0;
            require(online.facts.online_tournament_row()==1&&online.num_sub_options()==2&&online.sub_option_name(1)==u"Start a Tournament","online: Start a Tournament under the privacy line alone");
            std::cout<<"crossbar "<<key<<": Host Actions lists the proposals line first while the server has proposals\n";
        }
        // (user 2026-12-19: "make the pb leaderboard always be in the menu") every offline mode: right under Party Play, else the end of
        // the first column; never past the eight rows the movie draws
        for(const char* key:{"Career","CareerPark","FreePlay","FreePlayPark"})if(tables.mode(key)){
            CrossbarMenuModel m(tables,loc.get(),key);
            require(tab_with(m,"PBs")<0,"offline: no PBs row while the PB Leaderboard is off");
            m.facts.pbs_available=true;
            const int t=tab_with(m,"PBs");
            require(t>=0,"offline: a PBs row in every free skate mode");
            const auto rows=rows_of(m,t);
            const auto party=std::find(rows.begin(),rows.end(),std::string("PartyPlay"));
            require(party==rows.end()?t==0&&rows.back()=="PBs":party+1!=rows.end()&&*(party+1)=="PBs","offline: PBs under Party Play (else last in the first column)");
            require(rows.size()<=8,"offline: the PBs column fits the movie's eight rows");
            std::cout<<"crossbar "<<key<<": PBs in column "<<t<<" of "<<rows.size()<<" rows\n";
        }
        // ==== close game ==== every pause menu the port opens: Check for Updates, then Close Game as the last of at most eight rows
        for(const char* key:{"Career","CareerPark","FreePlay","FreePlayPark","#Party Play","ONLINE_FREESKATE","ONLINE_CHALLENGE"})if(tables.mode(key)){
            CrossbarMenuModel m(tables,loc.get(),key);m.facts.mods_available=true;
            const int t=tab_with(m,"CloseGame");
            require(t>=0,"every pause menu has a Close Game row");
            const auto rows=rows_of(m,t);
            require(rows.size()>=2&&rows.size()<=8&&rows.back()=="CloseGame"&&rows[rows.size()-2]=="SignIn","Close Game is the last row, right under Check for Updates");
        }
    }
    CrossbarScreen park_screen({core,nullptr},park_model);PauseFrontEnd park_fe(park_screen,nullptr);
    park_fe.toggle();park_fe.update(2.0);require(park_screen.ready()&&!park_screen.selected_item_enabled(),"disabled park selection stays disabled after authored initialization");
    (void)park_screen.take_sounds();const auto events_before=park_fe.events;
    park_fe.input(FeInput::select);
    require(park_fe.events==events_before&&park_screen.take_sounds().empty(),"disabled selection does not dispatch or emit successful select cue");
    { // ==== party row ==== the same for Career > Online > Online Party
        CrossbarMenuModel party(tables,loc.get(),"Career");party.move_menu(1);
        for(int i=0;i<8&&party.current_item()&&party.current_item()->name!="XBLPartyInvite";++i)party.move_option(1);
        require(party.current_item()&&party.current_item()->name=="XBLPartyInvite","Career's Online tab has the party row");
        CrossbarScreen party_screen({core,nullptr},party);PauseFrontEnd party_fe(party_screen,nullptr);
        party_fe.toggle();party_fe.update(2.0);
        require(party_screen.ready()&&!party_screen.selected_item_enabled(),"the party row is greyed");
        (void)party_screen.take_sounds();const auto before=party_fe.events;
        party_fe.input(FeInput::select);
        require(party_fe.events==before&&party_screen.take_sounds().empty()&&party.menu_level()==1,"A on the party row does nothing: no list, no sound");
    }
    CrossbarMenuModel model(tables, loc.get(), "Career");
    model.progression.values = {6, 7, 0, 0, -5220};
    CrossbarScreen screen({core, dimmer}, model);
    screen.open();
    screen.update(2.0);
    auto* finished=screen.player()->root().find("mProgressionPanel.mBoardsales.textLabel");
    require(finished&&finished->text()==u"-5,220","Finish banner must use supplied board sales, not authored sample");
    screen.close();screen.update(1.0);
    model.progression.values={-1,0,0,0,0};screen.open();screen.update(2.0);
    auto* welcome=screen.player()->root().find("mProgressionPanel");
    require(welcome&&welcome->current_frame()==0,"Fresh career welcome ran into sample milestone frame");
    screen.update(2.0);
    require(welcome->current_frame()==0,"Welcome must remain on its authored stop frame");
    const auto& ev = screen.events();
    auto has = [&](const std::string& e) { return std::find(ev.begin(), ev.end(), e) != ev.end(); };
    if (!has("Game.OnScreenIntroComplete")) {
        for (const auto& e : ev) std::cout << "  event: " << e << "\n";
        for (const auto& w : screen.warnings()) std::cout << "  warning: " << w << "\n";
    }
    require(has("Game.OnScreenLoaded") && has("Game.OnScreenIntroComplete") &&
            has("ScreenManager.SetScreenState FECrossBarScreenMode_InitialiseMenu"),
            "OpenScreen -> intro -> IntroComplete -> InitialiseMenu");
    require(screen.blur().enabled && screen.blur().radius[0] == 8.f && screen.blur().tint[0] == 90 &&
            screen.blur().tint[1] == 85 && screen.blur().tint[2] == 81, "FE blur ramps to radius 8, tint 90/85/81");
    std::vector<skate3::render::UiVertex> v;
    std::vector<skate3::render::UiBatch> b;
    screen.render(v, b);
    require(!v.empty() && !b.empty(), "open menu emits triangles");
    require(screen.warnings().empty() || std::none_of(screen.warnings().begin(), screen.warnings().end(),
            [](const std::string& w) { return w.find("opcode") != std::string::npos; }), "frame scripts use only supported opcodes");

    if (loc) {
        require(model.option_name(1, 0) == u"Edit Skaters" && model.option_name(6, 0) == u"Party Play", "localized rows, ##literal");
        require(model.localize("##Version V.0.3.4 (build 671478)") == u"Version V.0.3.4 (build 671478)", "a ##literal keeps its own brackets");
        require(model.mode_title() == u"Career" && model.menu_name(0) == u"Main", "breadcrumb strings");
        require(model.option_helper_description() == u"Access challenges and locations", "selected row help");
    }
    screen.navigate_option(1);
    require(model.current_option_index() == 1, "D-pad down selects the next row");
    require(screen.take_sounds() == std::vector<std::string>{"FE_SOUND_CORE_NAV_DOWN"},
            "successful option navigation emits the retail down cue");
    screen.navigate_menu(1);
    require(model.current_menu_index() == 1, "D-pad right selects the next section");
    // TU3 StartHub ReceiveInput 8261B560: fe crossbar_right / crossbar_left (key low halves) on a section change.
    require(screen.take_sounds() == std::vector<std::string>{"FE sound 0x4D8283E0"},
            "right section navigation emits fe crossbar_right");
    screen.navigate_menu(-1);
    require(model.current_menu_index() == 0, "D-pad left selects the previous section");
    require(screen.take_sounds() == std::vector<std::string>{"FE sound 0x5DF24641"},
            "left section navigation emits fe crossbar_left");
    screen.close();
    screen.update(1.0);
    require(!screen.is_open() && has("Game.OnScreenOutroComplete"), "CloseScreen -> outro -> OutroComplete -> DestroyScreen");
    require(!screen.blur().enabled && screen.blur().radius[0] == 0.f && screen.blur().tint[2] == 255, "FE blur runs back out after close");
}
// Career > Main > Challenge Map: the row pushes FE state 17 over the crossbar, the retail
// challengemap.apt class code (and every control it uses) runs in the ActionScript runtime.
// ==== saves ==== the save icon's place (save_icon_state.hpp / save_indicator.hpp): autosave.apt's own SetSavingVisible picks
// "central" (640,360) for Save_EnableTag("true") and "corner" (1148,630 less Screen_EdgeOffset) otherwise; TU3's 3.0 s rule.
void test_save_icon() {
    const std::filesystem::path ui = SKATE3_RETAIL_UI_DIR;
    const auto authored = ui / "authored";
    if (!std::filesystem::exists(authored / "source/controls/autosave.apt")) {
        std::cout << "SKIP save icon (extracted front end not present)\n";
        return;
    }
    std::vector<SkateTexture> textures;
    std::map<std::string, AptFontBinding> fonts;
    std::map<std::string, std::shared_ptr<AptMovieContext>> cache;
    const auto autosave = movie(authored, "source/controls/autosave", textures, fonts, nullptr, cache);
    require(autosave != nullptr, "autosave control loads");
    const auto wheel = [](SaveIndicator& s) { // the tag's place on the stage: root _x + mcWheel
        const auto* w = s.root().child("mcWheel");
        return w ? std::array<float, 2>{s.root().x() + w->x(), s.root().y() + w->y()} : std::array<float, 2>{-1.f, -1.f};
    };
    const auto at = [](const std::array<float, 2>& p, float x, float y) { return near(p[0], x, 0.5f) && near(p[1], y, 0.5f); };
    const auto backdrop = [](const SaveIndicator& s) {
        std::vector<skate3::render::UiVertex> v;
        std::vector<skate3::render::UiBatch> b;
        s.render(v, b);
        return !b.empty() && b[0].vertex_count == 6 && v[0].texture == 0xffffffffu && v[0].colour[0] == 0.f && near(v[0].colour[3], 0.8f, 1e-6f);
    };
    set_apt_screen({1280, 720});
    save_icon::set_central(false);
    {
        SaveIndicator icon(autosave);
        require(!icon.visible(), "save icon starts hidden");
        icon.show(false);
        icon.update(1.0 / 60.0);
        require(icon.visible() && !icon.central() && at(wheel(icon), 1148.f, 630.f), "corner save icon: bottom right of the stage (1148,630)");
        require(!backdrop(icon), "corner save icon: no dim");
        icon.show(true);
        icon.update(1.0 / 60.0);
        require(icon.central() && at(wheel(icon), 640.f, 360.f), "central save icon: the stage centre (640,360)");
        require(backdrop(icon), "central save icon: RenderBackground (0,0,0,0.8) under it");
        icon.show(false);
        icon.update(1.0 / 60.0);
        require(at(wheel(icon), 1148.f, 630.f), "a corner write after a central one goes back to the corner");
    }
    { // OnUpdateIconVisibility: up until 3.0 s after the first write (a write while up does not restart it) and the write's 2.0 s
        SaveIndicator icon(autosave);
        icon.show(true);
        double t = 0.0;
        const auto run_to = [&](double until) { while (t + 1e-9 < until) { icon.update(0.01); t += 0.01; } };
        run_to(2.95);
        require(icon.visible(), "save icon still up at 2.95 s");
        run_to(3.05);
        require(!icon.visible(), "save icon hidden after 3.0 s");
        icon.show(false);
        t = 0.0;
        run_to(2.5);
        icon.show(false); // a second write 2.5 s in
        run_to(4.45);
        require(icon.visible(), "a second write keeps the icon for its own 2.0 s");
        run_to(4.55);
        require(!icon.visible(), "then it hides");
    }
    { // 4:3: main.apt's Screen_EdgeOffset 136 moves the corner in (UpdatePosition); the centre stays the centre
        set_apt_screen({960, 720});
        SaveIndicator icon(autosave);
        icon.show(false);
        icon.update(1.0 / 60.0);
        require(at(wheel(icon), 1012.f, 630.f), "4:3 corner save icon: 1148 - 136");
        icon.show(true);
        icon.update(1.0 / 60.0);
        require(at(wheel(icon), 640.f, 360.f), "4:3 central save icon: the centre");
    }
    { // wider than 16:9 (port extension): the corner follows the HUD out to the screen edge (21:9 2560x1080: offset -181)
        set_apt_screen({2560, 1080});
        SaveIndicator icon(autosave);
        icon.show(false);
        icon.update(1.0 / 60.0);
        require(at(wheel(icon), 1329.f, 630.f), "21:9 corner save icon: at the HUD's screen edge");
        icon.show(true);
        icon.update(1.0 / 60.0);
        require(at(wheel(icon), 640.f, 360.f), "21:9 central save icon: the centre");
    }
    set_apt_screen({1280, 720});
    { // the flag as it is at the write decides (EnableAutoSaveTag reads +0x1A0 when the write starts)
        const auto before = save_icon::last_request().serial;
        save_icon::set_central(true);
        save_icon::notify_write();
        save_icon::set_central(false);
        const auto r = save_icon::last_request();
        require(r.serial == before + 1 && r.central, "an Edit Skater write is centred even when the flag is cleared later that frame");
        save_icon::notify_write();
        require(!save_icon::last_request().central, "later writes: the corner");
    }
}

void test_challenge_map_flow() {
    const std::filesystem::path ui = SKATE3_RETAIL_UI_DIR, image = SKATE3_TU3_IMAGE;
    const auto authored = ui / "authored";
    if (!std::filesystem::exists(authored / "source/screens/map/challengemap.apt") || !std::filesystem::exists(image)) {
        std::cout << "SKIP challenge map flow (challengemap movie or TU3 image not present)\n";
        return;
    }
    if (const auto map_rx2 = authored / "source/images/map/map1024.rx2"; std::filesystem::exists(map_rx2)) {
        const auto decoded = decode_rx2_ui_textures(read(map_rx2), "map1024.rx2");
        require(decoded.size() == 1 && decoded[0].width == 1024 && decoded[0].height == 1024, "map1024 is one 1024x1024 DXT5 image");
        std::map<std::uint32_t, unsigned> colours;
        for (std::size_t i = 0; i < decoded[0].rgba.size(); i += 4 * 97)
            ++colours[(std::uint32_t{decoded[0].rgba[i]} << 16) | (std::uint32_t{decoded[0].rgba[i + 1]} << 8) | decoded[0].rgba[i + 2]];
        std::cout << "  map1024 distinct sampled colours: " << colours.size() << "\n";
        std::ofstream ppm(ui / "map1024-decoded.ppm", std::ios::binary);
        ppm << "P6 1024 1024 255\n";
        for (std::size_t i = 0; i < decoded[0].rgba.size(); i += 4) ppm.write(reinterpret_cast<const char*>(&decoded[0].rgba[i]), 3);
    }
    if (std::filesystem::exists(ui / "buttons.rx2")) {
        const auto bytes = read(ui / "buttons.rx2");
        const auto meta = parse_rx2(bytes, "buttons.rx2");
        const auto decoded = decode_rx2_ui_textures(bytes, "buttons.rx2");
        for (std::size_t t = 0; t < decoded.size(); ++t) {
            if (!decoded[t].name.ends_with("button_A.Texture")) continue;
            const auto& d = decoded[t];
            std::uint32_t x0 = d.width, y0 = d.height, x1 = 0, y1 = 0;
            for (std::uint32_t y = 0; y < d.height; ++y)
                for (std::uint32_t x = 0; x < d.width; ++x)
                    if (d.rgba[(std::size_t(y) * d.width + x) * 4 + 3] > 16) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
            std::cout << "  button_A " << d.width << "x" << d.height << " opaque " << x0 << "," << y0 << ".." << x1 << "," << y1 << " fetch0 " << std::hex << meta.textures[t].fetch[0] << std::dec << "\n";
        }
    }
    const auto tables = CrossbarTables::extract(read(image), 0x82000000u);
    require(tables.apt_keys.size() == 56 && tables.apt_keys.at("AptUp") == 0xe && tables.apt_keys.at("AptStart") == 0x12d, "Apt key table");
    std::unique_ptr<AptLocalization> loc;
    if (std::filesystem::exists(ui / "english-global.bin"))
        loc = std::make_unique<AptLocalization>(AptLocalization::parse(read(ui / "english-global.bin"), read(ui / "english-histogram.bin")));
    std::map<std::string, AptFontBinding> fonts;
    if (std::filesystem::exists(ui / "futuraheavy.bmpFont"))
        fonts["Futura Std Medium"] = {parse_apt_bitmap_font(read(ui / "futuraheavy.bmpFont")), {0, 512, 512}};
    std::vector<SkateTexture> textures;
    std::map<std::string, std::shared_ptr<AptMovieContext>> cache;
    const auto core = movie(authored, "source/screens/main/core_menu", textures, fonts, loc.get(), cache);
    const auto map_movie = movie(authored, "source/screens/map/challengemap", textures, fonts, loc.get(), cache);
    CrossbarMenuModel model(tables, loc.get(), "Career");
    CrossbarScreen crossbar({core, nullptr}, model);
    ChallengeMapModel map_model;
    const AptTextureBinding map_texture{999, 1024, 1024};
    std::vector<std::string> requested;
    ChallengeMapScreen map(map_movie, map_model, &tables, [&](std::string_view path) -> const AptTextureBinding* {
        requested.emplace_back(path);
        return path == "fe\\source\\images\\map\\map1024" ? &map_texture : nullptr;
    });
    PauseFrontEnd fe(crossbar, &map);
    auto run = [&](double seconds) { for (double t = 0; t < seconds; t += 1.0 / 60.0) fe.update(1.0 / 60.0); };
    fe.toggle();
    run(2.0);
    require(crossbar.ready() && crossbar.selected_item() && crossbar.selected_item()->name == "ChallengeMap", "crossbar opens on Challenge Map");
    fe.input(FeInput::select);
    require(fe.in_challenge_map() && crossbar.closing() && map.is_open(), "select pushes the challenge map state and closes the crossbar");
    run(2.0);
    const auto& ev = map.events();
    auto has = [&](const std::string& e) { return std::find(ev.begin(), ev.end(), e) != ev.end(); };
    const auto warnings = map.warnings();
    for (const auto& w : warnings) std::cout << "  challengemap warning: " << w << "\n";
    for (const auto& e : ev) if (e.find("unhandled") != std::string::npos || e.find("not recovered") != std::string::npos) std::cout << "  challengemap event: " << e << "\n";
    if (auto* p = map.player(); p && !has("Game.OnScreenIntroComplete")) std::cout << "  root frame " << p->root().current_frame() << " playing " << p->root().playing() << " of " << p->root().frame_count() << "\n";
    require(has("Game.OnScreenLoaded") && has("Game.OnScreenIntroComplete"), "challengemap: OnLoaded -> intro -> IntroComplete");
    require(has("ScreenManager.SetScreenState 33") && std::find(requested.begin(), requested.end(), "fe\\source\\images\\map\\map1024") != requested.end(),
            "LoadDefaultMapTexture loads fe\\source\\images\\map\\map1024 through image_renderer");
    require(warnings.empty(), "challengemap class code runs without interpreter warnings");
    require(!crossbar.is_open(), "crossbar outro finished");
    require(crossbar.blur().enabled && crossbar.blur().radius[0] == 8.f, "pause blur stays up under the challenge map");
    std::vector<skate3::render::UiVertex> v;
    std::vector<skate3::render::UiBatch> b;
    fe.render(v, b);
    require(!v.empty(), "challenge map emits triangles");
    if (!std::any_of(v.begin(), v.end(), [](const auto& x) { return x.texture == 999u; })) {
        std::function<void(const AptInstance&, int)> dump = [&](const AptInstance& i, int depth) {
            std::string type;
            if (i.script) if (auto t = i.script->props.find("_type"); t != i.script->props.end()) type = t->second.to_string();
            std::cout << std::string(depth * 2, ' ') << "[" << i.depth() << "] '" << i.name() << "' char " << i.character_id() << " vis " << i.visible()
                      << " a " << i.alpha() << " type " << type << "\n";
            i.for_each_child([&](const AptInstance& c) { dump(c, depth + 1); });
        };
        if (auto* d = map.player()->root().find("mDefaultMapImage")) dump(*d, 1);
    }
    require(std::any_of(v.begin(), v.end(), [](const auto& x) { return x.texture == 999u; }), "default map image is drawn");
    auto* player = map.player();
    require(player && player->root().find("mcStuffPanel") && player->root().find("mcStuffPanel")->visible(), "ShowStuffMenu shows the stuff panel");
    fe.input(FeInput::legend);
    run(1.0);
    require(has("ScreenManager.SetScreenState 120"), "Y shows the legend");
    for (const auto& w : map.warnings()) std::cout << "  legend warning: " << w << "\n";
    fe.input(FeInput::back);
    require(has("ScreenManager.SetScreenState 130") && fe.in_challenge_map(), "B hides the legend first");
    fe.input(FeInput::back);
    require(!fe.in_challenge_map() && map.closing(), "B with no listing pops back to the crossbar");
    run(2.0);
    require(!map.is_open() && has("Game.OnScreenOutroComplete") && crossbar.ready(), "challenge map outro, crossbar reopens");
    require(model.current_option_index() == 0, "crossbar keeps its selection");
    // HOST: Start inside a row's list (a teleport from it closes the map the same way) leaves the model on its top list at that row:
    // the career map is not filled again on the next open (user 2026-12-16: back in a district's list with no way up)
    ChallengeMapModel::Item district;district.text=u"District";district.children.resize(2);
    map_model.items={district};map_model.selected=0;
    fe.input(FeInput::select);run(2.0);
    require(fe.in_challenge_map()&&map.ready(),"the challenge map again from the crossbar");
    fe.input(FeInput::select);
    require(map_model.sub_listing&&map_model.items.size()==2,"A on a row with children pushes its list");
    fe.toggle();
    require(!map_model.sub_listing&&map_model.items.size()==1&&map_model.items[0].text==u"District"&&map_model.selected==0&&map_model.stuff_title.empty(),
            "Start inside a list leaves the model on its top list");
    // ==== close game ==== left from Main is Options, up from its first row Close Game: A asks first, so the crossbar stays up under the host's popup
    run(2.0);
    fe.toggle();
    run(2.0);
    fe.input(FeInput::left);
    fe.input(FeInput::up);
    run(1.0);
    require(crossbar.selected_item() && crossbar.selected_item()->name == "CloseGame", "Options > Close Game");
    fe.input(FeInput::select);
    require(fe.online_action() == "CloseGame" && fe.in_crossbar() && !crossbar.closing(), "A on Close Game leaves the crossbar up and gives the host the action");
}
} // namespace

unsigned run_crossbar_tests() {
    {
        const auto text = format_apt_button_text(u"Press <B:Start> / <B:~A> to continue");
        require(text.text == u"Press \ue000 / \ue001 to continue", "native inline button tokens");
        require(text.images.at(u'\ue000') == "button_Start.Texture", "original Start image name");
        require(text.images.at(u'\ue001') == "button_A.Texture", "native optional tilde prefix");
        require(format_apt_button_text(u"<B:Start").text == u"<B:Start", "truncated tag remains readable");
        require(format_apt_button_text(u"unchanged | text").images.empty(), "ordinary bars are not icons");
        std::u16string many;for(int i=0;i<17;++i)many+=u"<B:A>";
        require(format_apt_button_text(many).images.size()==16,"native sixteen-inline-icon capacity");
    }
    test_colour_and_format();
    test_fe_blur();
    test_help_mods();
    test_close_game_row();
    test_plain_words();
    test_party_row();
    test_retail_flow();
    test_save_icon();
    test_challenge_map_flow();
    return checks;
}
