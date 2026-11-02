#include "const_demo.h"

#include <iostream>

struct Settings
{
    int width;
    int height;
};

class Viewport
{
public:
    Viewport(int viewport_width, int viewport_height)
        : width_(viewport_width),
          height_(viewport_height)
    {
    }

    int area() const
    {
        return width_ * height_;
    }

    bool contains(int x, int y) const
    {
        return x >= 0 && x < width_ && y >= 0 && y < height_;
    }

    void resize(int new_width, int new_height)
    {
        width_ = new_width;
        height_ = new_height;
    }

    void print(const char* label) const
    {
        std::cout << label << ": " << width_ << "x" << height_ << ", area " << area() << '\n';
    }

private:
    int width_;
    int height_;
};

void print_settings(const char* label, const Settings& settings)
{
    std::cout << label << ": " << settings.width << "x" << settings.height << '\n';
}

void print_settings_address(const char* label, const Settings& settings)
{
    std::cout << label << ": " << &settings << '\n';
}

void run_const_variables_substep()
{
    std::cout << "\n6.1 Const variables\n";

    int frame_count = 1;
    frame_count += 1;
    std::cout << "mutable frame count: " << frame_count << '\n';

    const int max_frames_in_flight = 2;
    std::cout << "const max frames in flight: " << max_frames_in_flight << '\n';

    // This does not compile: max_frames_in_flight is read-only through this name.
    // max_frames_in_flight += 1;

    Settings window{1280, 720};
    window.width = 1920;
    print_settings("mutable settings", window);

    const Settings default_window{800, 600};
    print_settings("const settings", default_window);

    // This does not compile: members of a const object are read-only through this object.
    // default_window.width = 1024;

    Settings editable_copy = default_window;
    editable_copy.width = 1024;
    print_settings("editable copy of const settings", editable_copy);
    print_settings("original const settings", default_window);
}

void inspect_by_value(Settings settings)
{
    print_settings("inspect_by_value copy", settings);
    print_settings_address("inspect_by_value address", settings);

    settings.width = 1;
    print_settings("inspect_by_value mutated copy", settings);
}

void resize_by_mutable_reference(Settings& settings)
{
    settings.width = 1024;
    settings.height = 768;
}

void inspect_by_const_reference(const Settings& settings)
{
    print_settings("inspect_by_const_reference borrowed object", settings);
    print_settings_address("inspect_by_const_reference address", settings);

    // This does not compile: the reference is read-only.
    // settings.width = 1;
}

void run_const_references_substep()
{
    std::cout << "\n6.2 Const references\n";

    Settings window{1280, 720};
    print_settings("original window", window);
    print_settings_address("original window address", window);

    inspect_by_value(window);
    print_settings("after inspect_by_value", window);

    inspect_by_const_reference(window);
    print_settings("after inspect_by_const_reference", window);

    resize_by_mutable_reference(window);
    print_settings("after resize_by_mutable_reference", window);

    const Settings fixed_window{800, 600};
    inspect_by_const_reference(fixed_window);

    // This does not compile: a mutable reference cannot bind to a const object.
   //  resize_by_mutable_reference(fixed_window);
}

void inspect_optional_settings(const Settings* settings)
{
    if (settings == nullptr)
    {
        std::cout << "inspect_optional_settings: no settings provided\n";
        return;
    }

    print_settings("inspect_optional_settings borrowed read-only", *settings);

    // This does not compile: pointer-to-const forbids mutation through this pointer.
    // settings->width = 1;
}

void run_const_pointers_substep()
{
    std::cout << "\n6.3 Const pointers\n";

    Settings window{1280, 720};
    Settings fallback{800, 600};

    const Settings* pointer_to_const = &window;
    print_settings("pointer_to_const reads window", *pointer_to_const);

    pointer_to_const = &fallback;
    print_settings("pointer_to_const reseated to fallback", *pointer_to_const);

    pointer_to_const = nullptr;
    inspect_optional_settings(pointer_to_const);

    Settings* const const_pointer = &window;
    const_pointer->width = 1920;
    print_settings("const_pointer mutated window", window);

    // This does not compile: const_pointer itself cannot be reseated.
    // const_pointer = &fallback;

    const Settings* const const_pointer_to_const = &fallback;
    print_settings("const_pointer_to_const reads fallback", *const_pointer_to_const);

    // These do not compile:
    // const_pointer_to_const->width = 1024;
    // const_pointer_to_const = &window;
}

void print_viewport_report(const Viewport& viewport)
{
    viewport.print("report viewport");
    std::cout << "contains 10,10: " << viewport.contains(10, 10) << '\n';

    // This does not compile: viewport is const inside this function.
    // viewport.resize(640, 480);
}

void run_const_member_functions_substep()
{
    std::cout << "\n6.4 Const member functions\n";

    Viewport viewport{1280, 720};
    viewport.print("mutable viewport");
    viewport.resize(1920, 1080);
    viewport.print("resized mutable viewport");

    const Viewport fixed_viewport{800, 600};
    fixed_viewport.print("const viewport");
    std::cout << "const viewport contains 900,100: " << fixed_viewport.contains(900, 100) << '\n';

    // This does not compile: resize is not a const member function.
    // fixed_viewport.resize(1024, 768);

    print_viewport_report(viewport);
    print_viewport_report(fixed_viewport);
}

void log_viewport_state(const Viewport& viewport)
{
    viewport.print("log_viewport_state");
}

void fit_viewport_to_settings(Viewport& viewport, const Settings& settings)
{
    viewport.resize(settings.width, settings.height);
}

void use_optional_override(const Settings* settings)
{
    if (settings == nullptr)
    {
        std::cout << "use_optional_override: using current settings\n";
        return;
    }

    print_settings("use_optional_override", *settings);
}

void run_const_correctness_substep()
{
    std::cout << "\n6.5 Const correctness\n";

    Viewport viewport{1280, 720};
    const Viewport read_only_viewport{800, 600};
    const Settings target_settings{1024, 768};

    log_viewport_state(viewport);
    log_viewport_state(read_only_viewport);

    fit_viewport_to_settings(viewport, target_settings);
    log_viewport_state(viewport);

    // This does not compile: the function promises to mutate the viewport.
    // fit_viewport_to_settings(read_only_viewport, target_settings);

    use_optional_override(&target_settings);
    use_optional_override(nullptr);

    std::cout << "const in interfaces tells callers which arguments may be mutated\n";
}

void run_const_demo()
{
    std::cout << "\nConst demo\n";
    // run_const_variables_substep();
    // run_const_references_substep();
    // run_const_pointers_substep();
    // run_const_member_functions_substep();
    run_const_correctness_substep();
}
