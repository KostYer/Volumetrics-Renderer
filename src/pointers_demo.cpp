#include "pointers_demo.h"

#include <array>
#include <iostream>
#include <memory>
#include <span>

struct Pixel
{
    int red;
    int green;
    int blue;
};

void print_pixel(const char* label, const Pixel& pixel)
{
    std::cout << label << ": ("
              << pixel.red << ", "
              << pixel.green << ", "
              << pixel.blue << ")\n";
}

void print_address(const char* label, const Pixel* pixel)
{
    std::cout << label << ": " << static_cast<const void*>(pixel) << '\n';
}

void run_object_reference_pointer_substep()
{
    std::cout << "\n2.1 Object vs reference vs pointer\n";

    Pixel sky{30, 80, 160};
    Pixel& sky_reference = sky;
    Pixel* sky_pointer = &sky;

    print_pixel("sky object", sky);
    print_address("address of sky object", &sky);

    sky_reference.red = 60;
    print_pixel("after writing through reference", sky);
    print_address("address through reference", &sky_reference);

    sky_pointer->green = 120;
    print_pixel("after writing through pointer", sky);
    print_address("address stored in pointer", sky_pointer);

    Pixel grass{20, 140, 60};
    sky_pointer = &grass;
    sky_pointer->blue = 90;

    print_pixel("sky after pointer was reseated", sky);
    print_pixel("grass after pointer write", grass);
    print_address("address of grass object", &grass);
    print_address("new address stored in pointer", sky_pointer);
}

void set_red_by_value(Pixel pixel, int red)
{
    pixel.red = red;
    print_pixel("inside value function", pixel);
}

void set_red_by_reference(Pixel& pixel, int red)
{
    pixel.red = red;
    print_pixel("inside reference function", pixel);
}

void set_red_by_pointer(Pixel* pixel, int red)
{
    if (pixel == nullptr)
    {
        std::cout << "inside pointer function: no pixel provided\n";
        return;
    }

    pixel->red = red;
    print_pixel("inside pointer function", *pixel);
}

void run_pass_value_reference_pointer_substep()
{
    std::cout << "\n2.2 Pass by value vs reference vs pointer\n";

    Pixel color{10, 20, 30};
    print_pixel("original color", color);

    set_red_by_value(color, 100);
    print_pixel("after pass by value", color);

    set_red_by_reference(color, 150);
    print_pixel("after pass by reference", color);

    set_red_by_pointer(&color, 200);
    print_pixel("after pass by pointer", color);

    set_red_by_pointer(nullptr, 250);
    print_pixel("after null pointer call", color);
}

void draw_required_pixel(Pixel& pixel)
{
    pixel.green = 255;
    print_pixel("required pixel was drawn", pixel);
}

void draw_optional_pixel(Pixel* pixel)
{
    if (pixel == nullptr)
    {
        std::cout << "optional pixel was not provided\n";
        return;
    }

    pixel->blue = 255;
    print_pixel("optional pixel was drawn", *pixel);
}

void run_nullability_substep()
{
    std::cout << "\n2.3 Nullability\n";

    Pixel required{40, 50, 60};
    Pixel optional{70, 80, 90};

    draw_required_pixel(required);
    print_pixel("after required reference call", required);

    draw_optional_pixel(&optional);
    print_pixel("after optional pointer call", optional);

    Pixel* missing_pixel = nullptr;
    draw_optional_pixel(missing_pixel);
}

void run_dereference_member_access_substep()
{
    std::cout << "\n2.4 Dereference and member access\n";

    Pixel color{5, 15, 25};
    Pixel* color_pointer = &color;

    print_pixel("original color", color);
    print_address("address from &color", &color);
    print_address("address stored in color_pointer", color_pointer);

    (*color_pointer).red = 90;
    print_pixel("after (*color_pointer).red", color);

    color_pointer->green = 120;
    print_pixel("after color_pointer->green", color);

    Pixel copied_color = *color_pointer;
    copied_color.blue = 240;

    print_pixel("copied color after local change", copied_color);
    print_pixel("original color after copy changed", color);
}

int total_brightness_by_value(Pixel pixel)
{
    pixel.red = 0;
    return pixel.red + pixel.green + pixel.blue;
}

int total_brightness_by_const_reference(const Pixel& pixel)
{
    return pixel.red + pixel.green + pixel.blue;
}

void run_const_reference_substep()
{
    std::cout << "\n2.5 Const references\n";

    Pixel color{30, 40, 50};
    print_pixel("original color", color);
    print_address("address of original color", &color);

    const int copied_total = total_brightness_by_value(color);
    print_pixel("after pass by value brightness", color);
    std::cout << "brightness from copied value: " << copied_total << '\n';

    const Pixel& read_only_color = color;
    print_address("address through const reference", &read_only_color);

    const int borrowed_total = total_brightness_by_const_reference(color);
    print_pixel("after const reference brightness", color);
    std::cout << "brightness from const reference: " << borrowed_total << '\n';
}

void run_const_pointer_substep()
{
    std::cout << "\n2.6 Const pointers\n";

    Pixel sky{10, 20, 30};
    Pixel grass{40, 50, 60};

    const Pixel* pointer_to_const = &sky;
    print_pixel("pointer_to_const reads sky", *pointer_to_const);

    pointer_to_const = &grass;
    print_pixel("pointer_to_const reseated to grass", *pointer_to_const);

    Pixel* const const_pointer = &sky;
    const_pointer->red = 100;
    print_pixel("sky after const_pointer write", sky);

    const Pixel* const const_pointer_to_const = &grass;
    print_pixel("const_pointer_to_const reads grass", *const_pointer_to_const);
}

const Pixel* choose_visible_pixel(const Pixel* primary, const Pixel* fallback)
{
    if (primary != nullptr)
    {
        return primary;
    }

    return fallback;
}

void run_dangling_substep()
{
    std::cout << "\n2.7 Dangling references and dangling pointers\n";

    Pixel long_lived{80, 90, 100};
    const Pixel* selected = nullptr;

    {
        Pixel temporary{200, 210, 220};
        print_pixel("temporary while alive", temporary);

        selected = choose_visible_pixel(&temporary, &long_lived);
        print_pixel("selected while temporary is alive", *selected);
    }

    std::cout << "temporary is now out of scope\n";
    std::cout << "selected still stores an address, but that address no longer names a live Pixel\n";

    selected = choose_visible_pixel(nullptr, &long_lived);
    print_pixel("safe fallback selection", *selected);
}

void inspect_pixel(const Pixel* pixel)
{
    if (pixel == nullptr)
    {
        std::cout << "inspect borrowed pixel: none\n";
        return;
    }

    print_pixel("inspect borrowed pixel", *pixel);
}

struct Palette
{
    Pixel background;
    Pixel highlight;
};

struct PixelPreview
{
    const Pixel* watched_pixel;
};

PixelPreview make_preview_for(const Pixel& pixel)
{
    return PixelPreview{&pixel};
}

void render_preview(const PixelPreview& preview)
{
    inspect_pixel(preview.watched_pixel);
}

void run_borrowing_owning_substep()
{
    std::cout << "\n2.8 Borrowing vs owning\n";

    Palette palette{
        Pixel{10, 20, 30},
        Pixel{90, 100, 110},
    };

    PixelPreview preview = make_preview_for(palette.highlight);

    print_pixel("palette owns highlight", palette.highlight);
    render_preview(preview);

    palette.highlight.red = 130;

    print_pixel("palette highlight after owner change", palette.highlight);
    render_preview(preview);

    std::cout << "preview borrows palette.highlight; it does not own or destroy it\n";
    std::cout << "preview must not outlive the palette object it points into\n";
}

struct TextureResource
{
    const char* name;

    explicit TextureResource(const char* resource_name)
        : name(resource_name)
    {
        std::cout << "load texture resource: " << name << '\n';
    }

    TextureResource(const TextureResource&) = delete;
    TextureResource& operator=(const TextureResource&) = delete;

    ~TextureResource()
    {
        std::cout << "release texture resource: " << name << '\n';
    }

    void bind() const
    {
        std::cout << "bind texture resource: " << name << '\n';
    }
};

std::unique_ptr<TextureResource> load_texture(const char* name)
{
    return std::make_unique<TextureResource>(name);
}

void draw_with_borrowed_texture(const TextureResource& texture)
{
    texture.bind();
    std::cout << "draw uses the texture but does not own it\n";
}

void upload_and_take_ownership(std::unique_ptr<TextureResource> texture)
{
    texture->bind();
    std::cout << "upload function now owns this texture\n";
}

void brighten_row(std::span<Pixel> row)
{
    for (Pixel& pixel : row)
    {
        pixel.red += 10;
    }
}

void run_common_pointer_like_tools_substep()
{
    std::cout << "\n2.9 Common pointer-like tools\n";

    std::cout << "\nRequired borrowed object\n";
    Pixel surface_color{10, 20, 30};
    Pixel& required_color = surface_color;
    const Pixel& read_only_color = surface_color;

    required_color.red = 40;
    print_pixel("T& can modify the required object", surface_color);
    print_pixel("const T& can read without copying", read_only_color);

    std::cout << "\nOptional borrowed object\n";
    Pixel* optional_color = &surface_color;
    optional_color->green = 50;
    inspect_pixel(optional_color);

    optional_color = nullptr;
    inspect_pixel(optional_color);

    std::cout << "\nExclusive ownership\n";
    std::unique_ptr<TextureResource> texture = load_texture("albedo");
    draw_with_borrowed_texture(*texture);

    // This does not compile: unique ownership cannot be copied.
    // std::unique_ptr<TextureResource> copied_texture = texture;

    upload_and_take_ownership(std::move(texture));

    if (texture == nullptr)
    {
        std::cout << "texture is empty after ownership was moved\n";
    }

    std::cout << "\nShared ownership and weak observation\n";
    std::shared_ptr<TextureResource> material_texture = std::make_shared<TextureResource>("material-albedo");
    std::shared_ptr<TextureResource> second_draw_call_texture = material_texture;
    std::weak_ptr<TextureResource> preview_texture = material_texture;

    std::cout << "shared owners: " << material_texture.use_count() << '\n';

    if (const std::shared_ptr<TextureResource> locked_texture = preview_texture.lock())
    {
        locked_texture->bind();
        std::cout << "weak_ptr locked only because shared owners still exist\n";
    }

    material_texture.reset();
    second_draw_call_texture.reset();

    if (preview_texture.expired())
    {
        std::cout << "weak_ptr sees that the shared texture is gone\n";
    }

    std::cout << "\nBorrowed contiguous range\n";
    std::array<Pixel, 2> row{
        Pixel{1, 2, 3},
        Pixel{4, 5, 6},
    };
    std::span<Pixel> row_view{row};
    brighten_row(row_view);
    print_pixel("span changed first row pixel", row[0]);
    print_pixel("span changed second row pixel", row[1]);
}

void pointer_test()
{
    Pixel owned_by_scope{90, 100, 110};
    Pixel* borrowed_pointer = &owned_by_scope; 
    
    
    Pixel pixel_other {0, 0, 0};
    Pixel& ref_to_pixel = pixel_other;
    
    ref_to_pixel.blue = 111;
    
    borrowed_pointer->red = 130;
    
    print_pixel("pointer_test", *borrowed_pointer);
    
    print_pixel("pixel_other", pixel_other);
}

void run_pointers_demo()
{
    std::cout << "\nPointers and references demo\n";
    /*run_object_reference_pointer_substep();
    run_pass_value_reference_pointer_substep();
    run_nullability_substep();
    run_dereference_member_access_substep();
    run_const_reference_substep();
    run_const_pointer_substep();
    run_dangling_substep();*/
    // run_borrowing_owning_substep();
    run_common_pointer_like_tools_substep();
    
   // pointer_test();
}
