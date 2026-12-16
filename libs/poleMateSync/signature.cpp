#include "poleMateSync/signature.h"

#include <cstdint>

namespace kalkyl::polematesync {

std::string fnv1a64Hex(std::string_view bytes) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const char c : bytes) {
        hash ^= static_cast<unsigned char>(c);
        hash *= 1099511628211ULL;
    }
    static const char digits[] = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[static_cast<std::size_t>(i)] = digits[hash & 0xF];
        hash >>= 4;
    }
    return out;
}

std::string layerSignature(applink::Json body) {
    if (body.is_object()) {
        body.erase("revision");
        body.erase("style");
    }
    return fnv1a64Hex(applink::dumpJson(body));
}

std::string routeSignature(applink::Json body) {
    if (body.is_object()) {
        body.erase("revision");
        body.erase("updateProfile");
    }
    return fnv1a64Hex(applink::dumpJson(body));
}

} // namespace kalkyl::polematesync
