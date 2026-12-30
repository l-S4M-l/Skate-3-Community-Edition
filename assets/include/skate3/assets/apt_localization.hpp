#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace skate3::assets {
// Retail EA Localizer category plus its UCS2 histogram table.
class AptLocalization {
public:
    static AptLocalization parse(std::span<const std::uint8_t> category,
                                 std::span<const std::uint8_t> histogram);
    std::optional<std::u16string> find(std::string_view key) const;
    // Another category searched when this one has no key (a DLC's strings, packed with their own histogram).
    void set_fallback(std::shared_ptr<const AptLocalization> next) { fallback_ = std::move(next); }
    // ==== plain words ==== HOST: the port's own words for the texts that name the console or its online service (the table in
    // apt_localization.cpp); find() gives them before the game's. `language`: the folder these strings came from ("english" ...).
    void use_plain_words(std::string_view language);
private:
    std::unordered_map<std::uint32_t,std::vector<std::uint8_t>> packed_;
    std::unordered_map<std::uint32_t,std::u16string> plain_; // ==== plain words ====
    std::vector<std::uint16_t> histogram_;
    std::shared_ptr<const AptLocalization> fallback_;
};
}
