#include "performance_memory_demo.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <vector>

namespace
{
struct RenderItem
{
    std::array<float, 16> transform;
    std::array<float, 4> tint;
    std::uint32_t material_id;
    std::uint32_t vertex_count;
};

RenderItem make_render_item(std::uint32_t material_id, std::uint32_t vertex_count)
{
    return RenderItem{
        std::array<float, 16>{
            1.0F, 0.0F, 0.0F, 0.0F,
            0.0F, 1.0F, 0.0F, 0.0F,
            0.0F, 0.0F, 1.0F, 0.0F,
            0.0F, 0.0F, 0.0F, 1.0F,
        },
        std::array<float, 4>{1.0F, 1.0F, 1.0F, 1.0F},
        material_id,
        vertex_count,
    };
}

std::uint32_t count_vertices_by_value(RenderItem item)
{
    return item.vertex_count;
}

std::uint32_t count_vertices_by_reference(const RenderItem& item)
{
    return item.vertex_count;
}

std::uint32_t sum_vertices_by_value(const std::vector<RenderItem>& items)
{
    std::uint32_t total = 0;

    for (const RenderItem& item : items)
    {
        total += count_vertices_by_value(item);
    }

    return total;
}

std::uint32_t sum_vertices_by_reference(const std::vector<RenderItem>& items)
{
    std::uint32_t total = 0;

    for (const RenderItem& item : items)
    {
        total += count_vertices_by_reference(item);
    }

    return total;
}

void inspect_by_value(RenderItem item, const RenderItem& original)
{
    std::cout << "caller item address: " << static_cast<const void*>(&original) << '\n';
    std::cout << "by-value parameter address: " << static_cast<const void*>(&item) << '\n';
}

void inspect_by_reference(const RenderItem& item, const RenderItem& original)
{
    std::cout << "caller item address: " << static_cast<const void*>(&original) << '\n';
    std::cout << "const-reference parameter address: " << static_cast<const void*>(&item) << '\n';
}
}

void run_performance_memory_demo()
{
    std::cout << "\nPerformance and memory layout demo\n";
    std::cout << "\n13.5/13.5 Passing by value vs reference in hot paths\n";

    const std::vector<RenderItem> items{
        make_render_item(10, 3),
        make_render_item(11, 6),
        make_render_item(12, 12),
    };

    std::cout << "sizeof(RenderItem): " << sizeof(RenderItem) << " bytes\n";
    std::cout << "first item address in vector: " << static_cast<const void*>(&items[0]) << '\n';

    inspect_by_value(items[0], items[0]);
    inspect_by_reference(items[0], items[0]);

    std::cout << "total vertices by value: " << sum_vertices_by_value(items) << '\n';
    std::cout << "total vertices by const reference: " << sum_vertices_by_reference(items) << '\n';
    std::cout << "passing a large object by value creates a parameter object for each call\n";
    std::cout << "passing by const reference borrows the original object without copying it\n";
    std::cout << "small cheap types can still be good by-value parameters\n";
}
