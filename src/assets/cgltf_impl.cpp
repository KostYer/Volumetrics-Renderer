#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

#include "assets/gltf_extras.h"
#include <cstring>
#include <string>
#include <vector>

namespace vr
{
template<class Predicate>
static bool match_property(const char* json, const char* key, Predicate test)
{
    if (!json) return false;
    const auto length = std::strlen(json);
    jsmn_parser parser;
    jsmn_init(&parser);
    const int count = jsmn_parse(&parser, json, length, nullptr, 0);
    if (count <= 0) return false;
    std::vector<jsmntok_t> tokens(static_cast<std::size_t>(count));
    jsmn_init(&parser);
    if (jsmn_parse(&parser, json, length, tokens.data(), tokens.size()) != count ||
        tokens[0].type != JSMN_OBJECT) return false;
    const auto matches = [&](const jsmntok_t& token, const char* expected)
    {
        if (token.type != JSMN_STRING) return false;
        std::string decoded(json + token.start, static_cast<std::size_t>(token.end - token.start));
        decoded.resize(cgltf_decode_string(decoded.data()));
        return decoded == expected;
    };
    int index = 1;
    for (int property = 0; property < tokens[0].size && index + 1 < count; ++property)
    {
        if (matches(tokens[index], key)) return test(tokens[index + 1], matches);
        index = cgltf_skip_json(tokens.data(), index + 1);
        if (index < 0) return false;
    }
    return false;
}

bool gltf_extras_has_string(const char* json, const char* key, const char* value)
{
    return match_property(json, key, [&](const auto& token, const auto& matches) {
        return matches(token, value);
    });
}

std::optional<bool> gltf_extras_bool(const char* json, const char* key)
{
    std::optional<bool> result;
    match_property(json, key, [&](const auto& token, const auto&) {
        if (token.type != JSMN_PRIMITIVE) return false;
        const std::string literal(json + token.start, token.end - token.start);
        if (literal == "true" || literal == "1") result = true;
        if (literal == "false" || literal == "0") result = false;
        return result.has_value();
    });
    return result;
}
}
