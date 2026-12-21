#pragma once
#include <optional>

namespace vr
{
// Reads a top-level string property using the GLB parser's JSON tokenizer.
bool gltf_extras_has_string(const char* json, const char* key, const char* value);
std::optional<bool> gltf_extras_bool(const char* json, const char* key);
}
