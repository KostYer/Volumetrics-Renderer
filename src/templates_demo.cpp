#include "templates_demo.h"

#include <array>
#include <cstddef>
#include <iostream>
#include <vector>

namespace
{
struct RenderLayer
{
    const char* name;
    int order;
};

bool operator<(RenderLayer left, RenderLayer right)
{
    return left.order < right.order;
}

std::ostream& operator<<(std::ostream& output, RenderLayer layer)
{
    output << layer.name << '(' << layer.order << ')';
    return output;
}

struct UnorderedSample
{
    int value;
};

struct UnprintableSample
{
    int value;
};

bool operator<(UnprintableSample left, UnprintableSample right)
{
    return left.value < right.value;
}

template <typename T>
T clamp_value(T value, T minimum, T maximum)
{
    if (value < minimum)
    {
        return minimum;
    }

    if (maximum < value)
    {
        return maximum;
    }

    return value;
}

template <typename T>
void print_clamped_sample(const char* label, T value, T minimum, T maximum)
{
    const T clamped = clamp_value(value, minimum, maximum);
    std::cout << label << ": input " << value << ", clamped " << clamped << '\n';
}

template <typename T>
class SampleBuffer
{
public:
    explicit SampleBuffer(const char* label)
        : label_(label)
    {
    }

    void add(T value)
    {
        values_.push_back(value);
    }

    const T& latest() const
    {
        return values_.back();
    }

    void print() const
    {
        std::cout << label_ << " has " << values_.size() << " samples\n";

        for (const T& value : values_)
        {
            std::cout << "  " << value << '\n';
        }
    }

private:
    const char* label_;
    std::vector<T> values_;
};

template <typename T, std::size_t Capacity>
class FixedSampleBuffer
{
public:
    explicit FixedSampleBuffer(const char* label)
        : label_(label)
    {
    }

    bool add(T value)
    {
        if (size_ == Capacity)
        {
            return false;
        }

        values_[size_] = value;
        ++size_;
        return true;
    }

    void print() const
    {
        std::cout << label_ << " size " << size_ << "/" << Capacity << '\n';

        for (std::size_t index = 0; index < size_; ++index)
        {
            std::cout << "  [" << index << "] " << values_[index] << '\n';
        }
    }

private:
    const char* label_;
    std::size_t size_ = 0;
    std::array<T, Capacity> values_{};
};
}

void run_templates_demo()
{
    std::cout << "\nTemplates demo\n";
    std::cout << "\n12.4/12.4 Non-type template parameters and fixed-size data\n";

   // std::size_t sss = 3;
    FixedSampleBuffer<int, 3> frame_times{"last frame times in milliseconds"};
    frame_times.add(16);
    frame_times.add(18);
    frame_times.add(15);
    const bool added_extra_frame_time = frame_times.add(17);
    frame_times.print();
    std::cout << "adding a fourth frame time succeeded: " << added_extra_frame_time << '\n';

    FixedSampleBuffer<RenderLayer, 2> layers{"visible render layers"};
    layers.add(RenderLayer{"background", 0});
    layers.add(RenderLayer{"effects", 3});
    const bool added_extra_layer = layers.add(RenderLayer{"ui", 5});
    layers.print();
    std::cout << "adding a third render layer succeeded: " << added_extra_layer << '\n';

    std::array<int, 3> rgb{255, 128, 32};
    std::array<int, 4> rgba{255, 128, 32, 255};
    std::cout << "rgb component count: " << rgb.size() << '\n';
    std::cout << "rgba component count: " << rgba.size() << '\n';
    std::cout << "FixedSampleBuffer<int, 3> and FixedSampleBuffer<int, 5> are different concrete types\n";

    // Bad pattern: UnorderedSample has no operator<.
    // clamp_value(UnorderedSample{2}, UnorderedSample{0}, UnorderedSample{5});
    //
    // Bad pattern: UnprintableSample has operator<, but no operator<<.
    // print_clamped_sample("sample", UnprintableSample{2}, UnprintableSample{0}, UnprintableSample{5});
    //
    // These fail only when those concrete template instantiations are needed.
    //
    // Bad pattern: runtime variables cannot be used as non-type template arguments.
    // std::size_t runtime_capacity = 3;
    // FixedSampleBuffer<int, runtime_capacity> invalid{"runtime-sized buffer"};
}
