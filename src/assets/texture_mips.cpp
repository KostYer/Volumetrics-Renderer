#include "assets/texture_mips.h"
#include "assets/asset_cache.h"
#include "renderer/dx12_helpers.h"
#include "platform/startup_trace.h"

#include <wincodec.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <stdexcept>

namespace vr
{
using Microsoft::WRL::ComPtr;
namespace
{
struct ComApartment
{
    HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComApartment()
    {
        if (FAILED(result) && result != RPC_E_CHANGED_MODE)
            throw std::runtime_error("Cannot initialize image decoder COM apartment.");
    }
    ~ComApartment() { if (SUCCEEDED(result)) CoUninitialize(); }
};

}

std::vector<MipImage> decode_image_mips(const ImportedImage& image)
{
    StartupTimer timer("Texture decode/mips: " + image.name);
    MipImage base;
    if (!image.encoded_bytes.empty())
    {
        ComApartment apartment;
        ComPtr<IWICImagingFactory> factory;
        throw_if_failed(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
            IID_PPV_ARGS(&factory)), "Cannot create WIC image decoder.");
        ComPtr<IWICStream> stream;
        throw_if_failed(factory->CreateStream(&stream), "Cannot create image stream.");
        if (image.encoded_bytes.size() > (std::numeric_limits<DWORD>::max)())
            throw std::runtime_error("Encoded image is too large.");
        throw_if_failed(stream->InitializeFromMemory(const_cast<BYTE*>(image.encoded_bytes.data()),
            static_cast<DWORD>(image.encoded_bytes.size())), "Cannot read embedded image stream.");
        ComPtr<IWICBitmapDecoder> decoder;
        throw_if_failed(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad,
            &decoder), "Cannot decode embedded PNG/JPEG.");
        ComPtr<IWICBitmapFrameDecode> frame;
        throw_if_failed(decoder->GetFrame(0, &frame), "Cannot read image frame.");
        throw_if_failed(frame->GetSize(&base.width, &base.height), "Cannot read image size.");
        if (base.width == 0 || base.height == 0 || base.width > 8192 || base.height > 8192)
            throw std::runtime_error("Material image dimensions must be 1..8192.");
        ComPtr<IWICFormatConverter> converter;
        throw_if_failed(factory->CreateFormatConverter(&converter), "Cannot create RGBA converter.");
        throw_if_failed(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA,
            WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "Cannot convert image to RGBA.");
        base.pixels.resize(std::size_t(base.width) * base.height * 4);
        throw_if_failed(converter->CopyPixels(nullptr, base.width * 4, static_cast<UINT>(base.pixels.size()),
            base.pixels.data()), "Cannot read image pixels.");
    }

    // Color mips decode/average/encode sRGB. Data mips average the stored values directly.
    std::array<float, 256> decode{};
    for (std::size_t i = 0; i < decode.size(); ++i)
    {
        const float value = float(i) / 255.0f;
        decode[i] = !image.srgb ? value : (value <= 0.04045f
            ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f));
    }
    std::vector<MipImage> levels;
    levels.push_back(std::move(base));
    while (levels.back().width > 1 || levels.back().height > 1)
    {
        const auto& source = levels.back();
        MipImage target;
        target.width = (std::max)(1U, source.width / 2);
        target.height = (std::max)(1U, source.height / 2);
        target.pixels.resize(std::size_t(target.width) * target.height * 4);
        for (UINT y = 0; y < target.height; ++y)
            for (UINT x = 0; x < target.width; ++x)
            {
                float sum[4]{};
                UINT count = 0;
                // Proportional coverage also includes the last row/column of odd-sized images.
                const UINT x0 = x * source.width / target.width;
                const UINT x1 = (x + 1) * source.width / target.width;
                const UINT y0 = y * source.height / target.height;
                const UINT y1 = (y + 1) * source.height / target.height;
                for (UINT sy = y0; sy < y1; ++sy)
                    for (UINT sx = x0; sx < x1; ++sx)
                    {
                        const auto pixel = (std::size_t(sy) * source.width + sx) * 4;
                        for (UINT c = 0; c < 3; ++c) sum[c] += decode[source.pixels[pixel + c]];
                        sum[3] += float(source.pixels[pixel + 3]) / 255.0f;
                        ++count;
                    }
                for (UINT c = 0; c < 4; ++c)
                {
                    float value = sum[c] / float(count);
                    if (c < 3 && image.srgb) value = value <= 0.0031308f ? 12.92f * value
                        : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
                    target.pixels[(std::size_t(y) * target.width + x) * 4 + c] =
                        static_cast<std::uint8_t>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
                }
            }
        levels.push_back(std::move(target));
    }
    return levels;
}

namespace
{
constexpr std::uint64_t mip_magic = 0x56525445584d4950;
// Bump when decoding/filtering rules or the cache format change.
constexpr std::uint64_t mip_version = 1;
using MipHeader = std::array<std::uint64_t, 8>;

std::uint64_t image_key(const ImportedImage& image)
{
    const std::uint64_t role = image.srgb ? 1 : 0;
    auto hash = cache_hash_bytes(0, &role, sizeof(role));
    return cache_hash_bytes(hash, image.encoded_bytes.data(), image.encoded_bytes.size());
}

std::uint64_t mip_checksum(const std::vector<MipImage>& levels)
{
    std::uint64_t hash = 0;
    for (const auto& mip : levels)
    {
        const std::uint32_t dimensions[]{mip.width, mip.height};
        hash = cache_hash_bytes(hash, dimensions, sizeof(dimensions));
        hash = cache_hash_bytes(hash, mip.pixels.data(), mip.pixels.size());
    }
    return hash;
}

bool read_mips(const std::filesystem::path& path, std::uint64_t key, bool srgb,
    std::vector<MipImage>& levels)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return false;
    const auto size = file.tellg();
    file.seekg(0);
    MipHeader header{};
    if (!file.read(reinterpret_cast<char*>(header.data()), sizeof(header)) ||
        header[0] != mip_magic || header[1] != mip_version || header[2] != (srgb ? 1u : 0u) ||
        header[3] != key || header[4] == 0 || header[4] > 8192 || header[5] == 0 || header[5] > 8192)
        return false;
    auto width = static_cast<std::uint32_t>(header[4]);
    auto height = static_cast<std::uint32_t>(header[5]);
    std::uint64_t expected_bytes = sizeof(header), expected_levels = 0;
    for (;;)
    {
        expected_bytes += std::uint64_t(width) * height * 4;
        ++expected_levels;
        if (width == 1 && height == 1) break;
        width = (std::max)(1u, width / 2);
        height = (std::max)(1u, height / 2);
    }
    if (header[6] != expected_levels || size != static_cast<std::streamoff>(expected_bytes)) return false;
    width = static_cast<std::uint32_t>(header[4]);
    height = static_cast<std::uint32_t>(header[5]);
    for (std::uint64_t i = 0; i < expected_levels; ++i)
    {
        MipImage mip;
        mip.width = width;
        mip.height = height;
        mip.pixels.resize(std::size_t(width) * height * 4);
        if (!file.read(reinterpret_cast<char*>(mip.pixels.data()),
            static_cast<std::streamsize>(mip.pixels.size()))) return false;
        levels.push_back(std::move(mip));
        width = (std::max)(1u, width / 2);
        height = (std::max)(1u, height / 2);
    }
    return mip_checksum(levels) == header[7];
}
}

std::vector<MipImage> load_image_mips_cached(const ImportedImage& image,
    const std::filesystem::path& directory, bool* cache_hit)
{
    if (cache_hit) *cache_hit = false;
    if (directory.empty() || image.encoded_bytes.empty()) return decode_image_mips(image);
    std::filesystem::path path;
    std::uint64_t key = 0;
    try
    {
        key = image_key(image);
        path = cache_file_path(directory, mip_version, key);
        std::vector<MipImage> levels;
        if (read_mips(path, key, image.srgb, levels))
        {
            if (cache_hit) *cache_hit = true;
            return levels;
        }
    }
    catch (const std::exception&) { /* Regenerate if the local cache is unusable. */ }
    auto levels = decode_image_mips(image);
    if (!path.empty())
        write_cache_file(path, [&](std::ostream& file) {
            const MipHeader header{mip_magic, mip_version, image.srgb ? 1u : 0u, key,
                levels[0].width, levels[0].height, levels.size(), mip_checksum(levels)};
            file.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
            for (const auto& mip : levels)
                file.write(reinterpret_cast<const char*>(mip.pixels.data()),
                    static_cast<std::streamsize>(mip.pixels.size()));
        });
    return levels;
}
}
