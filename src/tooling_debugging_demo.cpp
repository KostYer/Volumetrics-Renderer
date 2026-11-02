#include "tooling_debugging_demo.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

#if defined(_MSC_VER)
#define RENDERING_JOURNEY_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define RENDERING_JOURNEY_NOINLINE __attribute__((noinline))
#else
#define RENDERING_JOURNEY_NOINLINE
#endif

namespace
{
struct ProfilePixel
{
    int red;
    int green;
    int blue;
};

struct TimedResult
{
    std::uint64_t checksum;
    long long elapsed_microseconds;
};

struct DebugSample
{
    int frame_id;
    int shaded_pixel_count;
};

int clamp_channel(int value)
{
    if (value < 0)
    {
        return 0;
    }

    if (value > 255)
    {
        return 255;
    }

    return value;
}

std::vector<ProfilePixel> make_gradient_image(std::size_t width, std::size_t height)
{
    std::vector<ProfilePixel> image;
    image.reserve(width * height);

    for (std::size_t y = 0; y < height; ++y)
    {
        for (std::size_t x = 0; x < width; ++x)
        {
            image.push_back(ProfilePixel{
                static_cast<int>((x * 255) / width),
                static_cast<int>((y * 255) / height),
                96,
            });
        }
    }

    return image;
}

RENDERING_JOURNEY_NOINLINE ProfilePixel tint_pixel(ProfilePixel pixel, int amount)
{
    return ProfilePixel{
        clamp_channel(pixel.red + amount),
        clamp_channel(pixel.green + amount),
        clamp_channel(pixel.blue + amount),
    };
}

std::uint64_t checksum_pixel(ProfilePixel pixel)
{
    return static_cast<std::uint64_t>(pixel.red)
        + static_cast<std::uint64_t>(pixel.green)
        + static_cast<std::uint64_t>(pixel.blue);
}

RENDERING_JOURNEY_NOINLINE TimedResult run_tint_workload(
    const std::vector<ProfilePixel>& image,
    int repeat_count)
{
    const auto start = std::chrono::steady_clock::now();

    std::uint64_t checksum = 0;

    for (int repeat = 0; repeat < repeat_count; ++repeat)
    {
        for (ProfilePixel pixel : image)
        {
            checksum += checksum_pixel(tint_pixel(pixel, 12 + (repeat % 3)));
        }
    }

    const auto finish = std::chrono::steady_clock::now();
    return TimedResult{
        checksum,
        std::chrono::duration_cast<std::chrono::microseconds>(finish - start).count(),
    };
}

RENDERING_JOURNEY_NOINLINE ProfilePixel average_3x3(
    const std::vector<ProfilePixel>& image,
    std::size_t width,
    std::size_t height,
    std::size_t center_x,
    std::size_t center_y)
{
    int red = 0;
    int green = 0;
    int blue = 0;
    int count = 0;

    const std::size_t min_y = center_y == 0 ? 0 : center_y - 1;
    const std::size_t max_y = center_y + 1 >= height ? height - 1 : center_y + 1;
    const std::size_t min_x = center_x == 0 ? 0 : center_x - 1;
    const std::size_t max_x = center_x + 1 >= width ? width - 1 : center_x + 1;

    for (std::size_t y = min_y; y <= max_y; ++y)
    {
        for (std::size_t x = min_x; x <= max_x; ++x)
        {
            const ProfilePixel pixel = image[(y * width) + x];
            red += pixel.red;
            green += pixel.green;
            blue += pixel.blue;
            ++count;
        }
    }

    return ProfilePixel{
        red / count,
        green / count,
        blue / count,
    };
}

RENDERING_JOURNEY_NOINLINE TimedResult run_blur_like_workload(
    const std::vector<ProfilePixel>& image,
    std::size_t width,
    std::size_t height,
    int repeat_count)
{
    const auto start = std::chrono::steady_clock::now();

    std::uint64_t checksum = 0;

    for (int repeat = 0; repeat < repeat_count; ++repeat)
    {
        for (std::size_t y = 0; y < height; ++y)
        {
            for (std::size_t x = 0; x < width; ++x)
            {
                checksum += checksum_pixel(average_3x3(image, width, height, x, y));
            }
        }
    }

    const auto finish = std::chrono::steady_clock::now();
    return TimedResult{
        checksum,
        std::chrono::duration_cast<std::chrono::microseconds>(finish - start).count(),
    };
}

void print_timed_result(const char* label, TimedResult result)
{
    std::cout << label
              << ": checksum " << result.checksum
              << ", elapsed " << result.elapsed_microseconds << " us\n";
}

void run_profile_batch(
    const std::vector<ProfilePixel>& image,
    std::size_t width,
    std::size_t height,
    int repeat_count)
{
    const TimedResult tint_result = run_tint_workload(image, repeat_count);
    const TimedResult blur_result = run_blur_like_workload(image, width, height, repeat_count);

    print_timed_result("tint workload", tint_result);
    print_timed_result("blur-like workload", blur_result);
}

void run_previous_profiler_demo(bool continuous_profile_mode)
{
    std::cout << "\n15.4/15.5 Profiler\n";

    constexpr std::size_t width = 512;
    constexpr std::size_t height = 512;
    constexpr int repeat_count = 160;
    const std::vector<ProfilePixel> image = make_gradient_image(width, height);

    std::cout << "profiling workload: " << width << "x" << height
              << " pixels, repeats " << repeat_count << '\n';

    if (continuous_profile_mode)
    {
        std::cout << "continuous profiling mode enabled; stop the process from Rider or press Ctrl+C when done\n";

        int batch_index = 1;

        while (true)
        {
            std::cout << "profile batch " << batch_index << '\n';
            run_profile_batch(image, width, height, repeat_count);
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            ++batch_index;
        }
    }

    run_profile_batch(image, width, height, repeat_count);

    std::cout << "a profiler identifies where time is actually spent\n";
    std::cout << "optimize the measured hot path, not the function that only looks suspicious\n";

    // Profiling practice:
    // 1. Add --profile-loop for a continuous profiling run.
    // 2. Compare run_tint_workload and run_blur_like_workload.
    // 3. Inspect whether average_3x3 appears in the hot path.
    // 4. Change one thing, then measure again.
}

void print_debug_sample(const char* label, const DebugSample& sample)
{
    std::cout << label
              << ": frame " << sample.frame_id
              << ", shaded pixels " << sample.shaded_pixel_count << '\n';
}

void run_safe_stack_reference_demo()
{
    DebugSample stack_sample{42, 4096};
    const DebugSample* observer = &stack_sample;

    print_debug_sample("valid stack object through observer", *observer);

    std::cout << "the observer is valid only while stack_sample is still alive\n";
}

void run_safe_owner_demo()
{
    const auto owned_sample = std::make_unique<DebugSample>(DebugSample{43, 8192});
    const DebugSample* observer = owned_sample.get();

    print_debug_sample("valid heap object through unique_ptr owner", *observer);

    std::cout << "when owned_sample is destroyed, observer must not be used\n";
}

void run_checked_index_demo()
{
    const std::vector<DebugSample> samples{
        DebugSample{44, 1024},
        DebugSample{45, 2048},
    };

    const std::size_t selected_index = 1;

    if (selected_index < samples.size())
    {
        print_debug_sample("bounds-checked vector lookup", samples[selected_index]);
    }
}

void show_deliberate_bug_notes()
{
    std::cout << "sanitizer practice bug is kept commented out so the normal demo stays safe\n";

    // Deliberate AddressSanitizer practice:
    // 1. Configure and build the debug-asan preset.
    // 2. Temporarily uncomment this block.
    // 3. Run the program and inspect the sanitizer report.
    //
    // DebugSample* raw_sample = new DebugSample{46, 16384};
    // delete raw_sample;
    // print_debug_sample("use-after-free sample", *raw_sample);
    //
    // The pointer value still exists after delete, but the DebugSample object is gone.
    // Dereferencing raw_sample after delete is undefined behavior.

    // Another bad pattern:
    //
    // const DebugSample* escaped_observer = nullptr;
    // {
    //     const auto owner = std::make_unique<DebugSample>(DebugSample{47, 32768});
    //     escaped_observer = owner.get();
    // }
    // print_debug_sample("dangling observer", *escaped_observer);
    //
    // escaped_observer points at storage whose owner has already destroyed the object.
}
}

void run_tooling_debugging_demo(bool continuous_profile_mode)
{
    std::cout << "\nTooling and debugging demo\n";

    if (continuous_profile_mode)
    {
        run_previous_profiler_demo(true);
        return;
    }

    std::cout << "\n15.5/15.5 Deliberately finding bugs like use-after-free\n";

    run_safe_stack_reference_demo();
    run_safe_owner_demo();
    run_checked_index_demo();
    show_deliberate_bug_notes();

    std::cout << "a memory bug is often about using a handle after the object lifetime ended\n";
    std::cout << "AddressSanitizer turns many of those silent mistakes into actionable reports\n";
}
