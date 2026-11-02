#include "lifetime_demo.h"

#include <iostream>

struct Tracer
{
    const char* name;

    explicit Tracer(const char* object_name)
        : name(object_name)
    {
        std::cout << "construct " << name << '\n';
    }

    ~Tracer()
    {
        std::cout << "destruct  " << name << '\n';
    }
};

struct ImageBuffer
{
    int width;
    int height;

    ImageBuffer(int image_width, int image_height)
        : width(image_width),
          height(image_height)
    {
        std::cout << "allocate image buffer " << width << "x" << height << '\n';
    }

    ~ImageBuffer()
    {
        std::cout << "release  image buffer " << width << "x" << height << '\n';
    }

    void clear()
    {
        std::cout << "clear    image buffer\n";
    }
};

void run_lifetime_demo()
{
    std::cout << "Lifetime demo\n";

    std::cout << "\n1. Scope controls lifetime\n";
    Tracer outer("outer");

    {
        Tracer inner("inner");
        std::cout << "inside nested scope\n";
    }

    std::cout << "back in outer scope\n";

    std::cout << "\n2. Constructors and destructors manage setup and cleanup\n";

    {
        ImageBuffer scratch(320, 200);
        scratch.clear();
    }

    std::cout << "scratch image buffer is gone\n";
}
