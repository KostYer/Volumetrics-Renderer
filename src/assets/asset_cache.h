#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <ostream>

namespace vr
{
// Fast content/integrity fingerprint for disposable local caches.
std::uint64_t cache_hash_bytes(std::uint64_t hash, const void* data, std::size_t size);
std::filesystem::path cache_file_path(const std::filesystem::path& directory,
    std::uint64_t version, std::uint64_t key);
// Publish only complete files. Storage failures never prevent loading the asset.
void write_cache_file(const std::filesystem::path& path, const std::function<void(std::ostream&)>& write);
}
