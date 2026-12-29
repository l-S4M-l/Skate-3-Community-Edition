#pragma once
// A plugin DLL's signature (mod/plugin.dll.sig), read as the launcher reads it (launcher/backend/plugin_signing.py): here
// because the primitives are.
#include "skate3/online/remote_look.hpp"

#include <sstream>

namespace skate3::online {

// Why `signature` is not `key`'s for exactly these bytes; empty: it is.
inline std::string plugin_signature_problem(std::string_view dll, const std::string& signature, const Key32& key) {
    const auto bytes = [](std::string_view s) { return ByteSpan(reinterpret_cast<const std::uint8_t*>(s.data()), s.size()); };
    if (signature.empty()) return "it is not signed (no mod/plugin.dll.sig)";
    std::istringstream in(signature);
    std::string header, version, name, hash, sig, code, more;
    if (!(in >> header >> version >> name >> hash >> sig >> code) || in >> more || header != "sce-plugin-signature" || version != "1" || name != "plugin.dll" || sig != "sig")
        return "its signature file is not a plugin signature";
    if (hash != to_hex(sha256(bytes(dll)))) return "its code is not what was signed";
    try {
        if (ed25519_verify(key, bytes(header + " 1\n" + name + " " + hash), unbase64(code))) return {};
    } catch (const std::exception&) {}
    return "its signature is not the Community Edition release key's";
}

} // namespace skate3::online
