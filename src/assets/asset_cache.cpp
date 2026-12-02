#include "assets/asset_cache.h"

#include <cstring>
#include <fstream>
#include <iomanip>
#include <random>
#include <sstream>

namespace vr
{
std::uint64_t cache_hash_bytes(std::uint64_t hash, const void* data, std::size_t size)
{
    // Process words rather than individual bytes: hundreds of MB of cached mesh
    // checksums should not themselves become a Debug startup bottleneck.
    const auto* bytes = static_cast<const unsigned char*>(data);
    std::size_t offset = 0;
    for (; offset + 8 <= size; offset += 8)
    {
        std::uint64_t word;
        std::memcpy(&word, bytes + offset, sizeof(word));
        hash ^= word;
        hash = ((hash << 27) | (hash >> 37)) * 0x9e3779b185ebca87ull + 0x165667b19e3779f9ull;
    }
    std::uint64_t tail = 0;
    if (offset < size) std::memcpy(&tail, bytes + offset, size - offset);
    hash ^= tail ^ size;
    hash ^= hash >> 33;
    hash *= 0xff51afd7ed558ccdull;
    hash ^= hash >> 33;
    hash *= 0xc4ceb9fe1a85ec53ull;
    return hash ^ (hash >> 33);
}

std::filesystem::path cache_file_path(const std::filesystem::path& directory,
    std::uint64_t version, std::uint64_t key)
{
    std::ostringstream name;
    name << "v" << version << '-' << std::hex << std::setfill('0') << std::setw(16) << key << ".bin";
    return directory / name.str();
}

void write_cache_file(const std::filesystem::path& path, const std::function<void(std::ostream&)>& write)
{
    std::filesystem::path temporary;
    try
    {
        std::error_code error;
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) return;
        std::random_device random;
        temporary = path;
        temporary += "." + std::to_string(random()) + "." + std::to_string(random()) + ".tmp";
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        if (file) write(file);
        file.close();
        if (file)
        {
            // Windows rename cannot replace an existing file. A concurrent
            // reader may miss during replacement, but never reads partial data.
            std::filesystem::remove(path, error);
            error.clear();
            std::filesystem::rename(temporary, path, error);
        }
    }
    catch (const std::exception&) { /* Cache storage is optional. */ }
    if (!temporary.empty())
    {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
    }
}
}
