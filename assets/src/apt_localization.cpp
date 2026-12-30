#include "skate3/assets/apt_localization.hpp"
#include <limits>
#include <stdexcept>
#include <utility>
namespace skate3::assets {
namespace {
std::uint32_t le32(std::span<const std::uint8_t>b,std::size_t o){if(o>b.size()||b.size()-o<4)throw std::runtime_error("APT language: truncated u32");return std::uint32_t(b[o])|(std::uint32_t(b[o+1])<<8)|(std::uint32_t(b[o+2])<<16)|(std::uint32_t(b[o+3])<<24);}
std::uint32_t hash(std::string_view s){std::uint32_t h=0xffffffffu;for(unsigned char c:s)h=h*33u+c;return h;}
std::span<const std::uint8_t> chunk(std::span<const std::uint8_t>b,std::uint32_t id){if(le32(b,0)!=id)throw std::runtime_error("APT language: wrong chunk id");const auto n=le32(b,4);if(n>b.size()-8)throw std::runtime_error("APT language: bad chunk size");return b.subspan(8,n);}

// ==== plain words ==== HOST: no text a player reads names the Xbox. The game's strings are the Xbox 360 release's, so
// they name its online service, its gamertags and the console itself. Each such string: its id, the port's words, and a string of the
// same tables whose text says it in the other languages ("": none does, they get the port's words too).
struct PlainWords { std::string_view id, words, other; };
constexpr PlainWords plain_words[]{
    {"ID_CROSSBAR_MULTIPLAYER", "Online", "ID_COMMON_ONLINE"},
    {"ID_CROSSBAR_XBOX_PARTY_INVITE", "Online Party", ""},
    {"ID_CROSSBAR_PARTY_INVITE_HELPER_TEXT", "Not available yet", "ID_ONLINE_HUB_UNAVAILABLE_TITLE"},
    {"ID_CROSSBAR_XBL_INVITE_LIVE_PARTY", "Invite Party", ""},
    {"ID_CROSSBAR_XBL_INVITE_LIVE_PARTY_MEMBERS", "Invite Party Members", ""},
    {"ID_CROSSBAR_XBL_PARTY_SESSIONS", "Show Party Sessions", ""},
    {"ID_CROSSBAR_CONTACTS_XBL_PARTY_SESSION_HELPER_TEXT", "Invite party members to your session", ""},
    {"ID_ONLINE_INVALID_GAMERTAG", "You need to be signed in to use this feature.", "ID_ONLINE_PLEASE_SIGN_IN"},
    {"ID_LEADERBOARD_HEADER_SKATER", "Name", "ID_LEADERBOARD_NAME_HEADER"},
    {"ID_ONLINE_HUB_VIEW_GAMERCARD", "View Profile", "ID_ONLINE_HUB_PS3_VIEW_PROFILE"},
    {"ID_ONLINE_DISCONNECT_FROM_XBL_SP", "You have lost your online connection. Please check your internet connection and sign in again to use online features.", "ID_ONLINE_DISCONNECT_FROM_EA_SERVER"},
    // nothing in this game asks for these yet; they are here so that whatever does later reads right
    {"ID_SCREEN_GAME_MODE_ONLINE", "Online", "ID_COMMON_ONLINE"},
    {"ID_CROSSBAR_SKATE_PARK_ONLINE", "Online", "ID_COMMON_ONLINE"},
    {"ID_LEADERBOARD_SELECT_POPUP_HEADER", "Online", "ID_COMMON_ONLINE"},
    {"ID_COMMON_GAMERTAG", "Name", "ID_COMMON_NAME"},
    {"ID_LEADERBOARD_GAMERTAG", "NAME", "ID_CAC_LABEL_NAME"},
    {"ID_LEADERBOARD_GAMERTAG_LOWER", "Name", "ID_COMMON_NAME"},
    {"ID_MESSENGER_SELECT_BUDDY", "Select name", ""},
    {"ID_LEADERBOARD_SELECT_GAMER_CARD", "View Profile", "ID_ONLINE_HUB_PS3_VIEW_PROFILE"},
    {"ID_LEADERBOARD_VIEW_GAMER_CARD", "View Profile", "ID_ONLINE_HUB_PS3_VIEW_PROFILE"},
    {"ID_MESSENGER_MENU_GAMER_CARD", "View Profile", "ID_ONLINE_HUB_PS3_VIEW_PROFILE"},
    {"ID_COMMON_ONLINE_NETWORK", "Online Store", ""},
    {"ID_CURRENCY_XBOX", "{0:d} Points", ""},
    {"ID_CONNECTING_PLAYSTATION_NETWORK", "Connecting ...", ""},
    {"ID_CROSSBAR_XBL_CREATE_PARTY", "Create Party", ""},
    {"ID_CROSSBAR_XBL_PARTY_INVITE", "Invite Party", ""},
    {"ID_COMMON_XBOX_GUIDE_SIGN_IN", "You must have a profile if you wish to save any progress.", ""},
    {"ID_CONFIRM_GAME_INVITE_MAIN_MENU", "You have chosen to join an online game session and will now be loaded into the appropriate game session.", ""},
    {"ID_DELETE_TEXT", "Deleting content. Please do not close the game.", ""},
    {"ID_DEMO_SPLASH_MASSIVE_CREDITS", "The advertisements in this game were served by Massive Inc.", ""},
    {"ID_EANATION_DESC", "You will need an account to play online.", ""},
    {"ID_FIRST_PARTY_NOT_CONNECTED", "You must be connected to the internet to use this online feature. Please check your connection and try again.", ""},
    {"ID_INPUT_CONNECT_CONTROLLER", "CONNECT A CONTROLLER", ""},
    {"ID_INPUT_INSERT_CONTROLLER", "Please connect controller {0:d}", ""},
    {"ID_PS3_CONTROLLER_PULLED_MESSAGE", "A controller has been disconnected, please reconnect the controller.", ""},
    {"ID_ONLINE_CANNOT_PLAY", "You cannot use this feature with this account.", ""},
    {"ID_ONLINE_CANNOT_SEND_MESSAGE", "You cannot use this feature with this account.", ""},
    {"ID_ONLINE_CANNOT_VIEW_CONTENT", "You cannot use this feature with this account.", ""},
    {"ID_ONLINE_CANNOT_VIEW_CONTENT_PRIVILEGE", "You cannot use this feature with this account.", ""},
    {"ID_ONLINE_CANNOT_VIEW_GAMERCARD", "You cannot use this feature with this account.", ""},
    {"ID_ONLINE_MP_PRIVILEGE_ERROR", "Your profile does not have permission to play online.", ""},
    {"ID_ONLINE_ERROR_PS3_AGE", "Online play is disabled on your account due to parental control restrictions.", ""},
    {"ID_ONLINE_ERROR_XBL_AGE_CONTENT", "Online play is disabled on your account due to parental control restrictions.", ""},
    {"ID_ONLINE_CHYRON_LOSTCONNECTIONXBOXLIVE", "You have lost your online connection and will now be removed from the current game session.", ""},
    {"ID_ONLINE_CONNECT_ERROR", "You must be online and signed in to use online features. Please check your internet connection and try again.", ""},
    {"ID_ONLINE_DISCONNECT_BY_USER_PS3", "You have signed out. Please sign in again to play online.", "ID_ONLINE_DISCONNECT_BY_USER"},
    {"ID_ONLINE_DISCONNECT_BY_USER_XBOX", "You have signed out. Please sign in again to play online.", "ID_ONLINE_DISCONNECT_BY_USER"},
    {"ID_ONLINE_DISCONNECT_FORCED_LOGOFF", "You were signed out because someone else signed in with your profile.", ""},
    {"ID_ONLINE_DISCONNECT_FORCED_LOGOFF_ONLINEGAME", "You were signed out because someone else signed in with your profile. You will now be returned Offline.", ""},
    {"ID_ONLINE_DISCONNECT_FROM_PS3", "You have lost your online connection. Please check your internet connection and sign in again to use online features.", "ID_ONLINE_DISCONNECT_FROM_EA_SERVER"},
    {"ID_ONLINE_DISCONNECT_FROM_PS3_SP", "You have lost your online connection. Please check your internet connection and sign in again to use online features.", "ID_ONLINE_DISCONNECT_FROM_EA_SERVER"},
    {"ID_ONLINE_DISCONNECT_FROM_XBL", "You have lost your online connection. The current session has ended and you will be returned to the Pause Menu.", "ID_ONLINE_DISCONNECT_FROM_EA_SERVER"},
    {"ID_ONLINE_GUESTACCOUNT_UNABLETOSAVE", "You are playing without a profile. You will not be able to save your game progress or play online.", ""},
    {"ID_ONLINE_INVALID_GAMERTAG_DEMO", "You must sign in to access online features in skate. Demo", ""},
    {"ID_ONLINE_NOT_IN_XBL_PARTY", "You are not connected to any other members of a party.", ""},
    {"ID_ONLINE_XPARTY_NOT_IN_PARTY", "You are not in a party.", ""},
    {"ID_ONLINE_XPARTY_ONLY_MEMBER", "You are the only member of your party.", ""},
    {"ID_POPUP_NO_HARD_DISC_AVAILABLE", "This feature requires a hard drive.", ""},
    {"ID_PRESELL_REQUIRED", "You do not have this content. To unlock it, please enter your code in Extras.", ""},
    {"ID_PROFILE_NOTIFY_LOGGEDIN", "You have signed into a profile. The current session has ended and you will be returned to the Press START screen.", ""},
    {"ID_PROFILE_NOTIFY_LOGGED_OUT", "You have signed out of your profile. The current session has ended and you will be returned to the Press START screen", ""},
    {"ID_PROFILE_NOT_LOGGED_IN", "NO PROFILE", ""},
    {"ID_PROJECT10_DESCRIPTION", "The Skate Share Pack lets you share your own creations. To activate it, please enter its code.", ""},
    {"MC_AUTOSAVE_WARNING2_XENON", "Please don't close the game while Autosaving.", ""},
    {"MC_CONFIRM_AUTOSAVE_OVERWRITE", "Autosave is saving your skater. Are you sure you want to overwrite your existing skater? Previously saved information will be lost.", ""},
    {"MC_CONFIRM_CANCEL_GAMERTAG_SIGN_IN", "Your profile is not signed in. You will not be able to save your game progress or play online. Do you wish to sign in to your profile now?", ""},
    {"MC_CONFIRM_CANCEL_GAMERTAG_SIGN_IN_DEMO", "Your profile is not signed in. You will not be able to play online.", ""},
    {"MC_SAVE", "Saving career progress ...^^^Please don't close the game.", ""},
};
// Strings whose other languages name the console where the English does not: the name goes, the sentence reads on without it.
constexpr std::string_view console_named[]{
    "MC_AUTOSAVE_WARNING2_PS3", // the boot's autosave warning (Italian, Spanish)
    "ID_AUTOSAVE_CAS", "ID_AUTOSAVE_PHOTO", "ID_AUTOSAVE_REPLAY", "ID_AUTOSAVE_TEXT", "ID_NEWCAREER_SHUTDOWN_WARNING",
    "ID_PS3_DISK_DONTPOWEROFF", "ID_PS3_DISK_MAKESPACE", "ID_PS3_INSTALLCONF", "ID_SESSION_EVENT_MESSAGE", "ID_XBOX_CONTROLLER_1_NAME",
    "ID_XBOX_CONTROLLER_2_NAME", "ID_XBOX_CONTROLLER_3_NAME", "ID_XBOX_CONTROLLER_4_NAME", "ID_XBOX_CONTROLLER_PULLED",
    "ID_XBOX_INSERT_CONTROLLER_1", "ID_XBOX_INSERT_CONTROLLER_2", "ID_XBOX_INSERT_CONTROLLER_3", "ID_XBOX_INSERT_CONTROLLER_4",
    "MC_SAVING",
};
constexpr std::pair<std::u16string_view, std::u16string_view> console_names[]{
    {u"Xbox LIVE-", u"Online-"}, {u" Xbox 360", u""}, {u" Xbox\u00a0360", u""}, {u"Xbox 360 ", u""}, {u" Xbox", u""}};
}
void AptLocalization::use_plain_words(std::string_view language){
    for(const auto& p:plain_words){
        auto text=language=="english"||p.other.empty()?std::nullopt:find(p.other);
        plain_[hash(p.id)]=text?std::move(*text):std::u16string(p.words.begin(),p.words.end());
    }
    // The one language that had a name of its own for the party row ("... Xbox LIVE"; the others said it in English).
    if(language=="french")plain_[hash("ID_CROSSBAR_XBOX_PARTY_INVITE")]=u"Groupe d\u2019amis";
    for(const auto id:console_named)if(auto text=find(id)){
        for(const auto& [name,instead]:console_names)
            for(auto at=text->find(name);at!=std::u16string::npos;at=text->find(name,at+instead.size()))text->replace(at,name.size(),instead);
        plain_[hash(id)]=std::move(*text);
    }
}
AptLocalization AptLocalization::parse(std::span<const std::uint8_t> category,std::span<const std::uint8_t> histogram){
    AptLocalization out;const auto c=chunk(category,0x39000),h=chunk(histogram,0x39001);
    const auto count=le32(c,0),records=le32(c,4),strings=le32(c,8);
    if(count>(c.size()/8)||records>c.size()||std::uint64_t(records)+std::uint64_t(count)*8>c.size()||strings>c.size())throw std::runtime_error("APT language: invalid category table");
    for(std::uint32_t i=0;i<count;i++){const auto o=records+std::size_t(i)*8;const auto key=le32(c,o),off=le32(c,o+4);if(off>=c.size()-strings)throw std::runtime_error("APT language: string offset out of bounds");const auto start=strings+off;auto end=start;while(end<c.size()&&c[end])++end;if(end==c.size())throw std::runtime_error("APT language: unterminated packed string");out.packed_.emplace(key,std::vector<std::uint8_t>(c.begin()+start,c.begin()+end+1));}
    const auto hc=le32(h,0);if(std::uint64_t(hc)*2>h.size()-4)throw std::runtime_error("APT language: invalid histogram");out.histogram_.reserve(hc);for(std::uint32_t i=0;i<hc;i++)out.histogram_.push_back(std::uint16_t(h[4+i*2])|(std::uint16_t(h[5+i*2])<<8));return out;
}
std::optional<std::u16string> AptLocalization::find(std::string_view key)const{
    const auto id=hash(key);if(const auto own=plain_.find(id);own!=plain_.end())return own->second; // ==== plain words ====
    const auto it=packed_.find(id);if(it==packed_.end())return fallback_?fallback_->find(key):std::nullopt;const auto& in=it->second;std::u16string out;std::size_t p=0;
    for(std::size_t n=0;n<4096&&p<in.size();++n){const auto b=in[p++];if(!b)break;std::uint16_t value=b;if(b>=128){const auto index=std::size_t(b);if(index>=histogram_.size())return std::nullopt;value=histogram_[index];if(value<128){if(!value)value=b;else{if(p>=in.size())return std::nullopt;const auto second=in[p++];if(second<128)value=0;else{const auto wi=std::size_t(128)*value+second-128;if(wi>=histogram_.size())return std::nullopt;value=histogram_[wi];}}}}if(value)out.push_back(static_cast<char16_t>(value));else if(!out.empty())break;}
    return out;
}
}
