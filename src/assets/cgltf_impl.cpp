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
bool gltf_extras_has_string(const char* json, const char* key, const char* value)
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
        if (matches(tokens[index], key)) return matches(tokens[index + 1], value);
        index = cgltf_skip_json(tokens.data(), index + 1);
        if (index < 0) return false;
    }
    return false;
}
}
