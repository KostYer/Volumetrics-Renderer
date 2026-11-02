#include "rendering_demo.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <vector>

struct Pixel
{
    int red;
    int green;
    int blue;
};

int clamp_channel(int value)
{
    return std::clamp(value, 0, 255);
}

Pixel make_pixel(int red, int green, int blue)
{
    return Pixel{
        clamp_channel(red),
        clamp_channel(green),
        clamp_channel(blue),
    };
}

struct Point
{
    int x;
    int y;
};

struct Vec2
{
    double x;
    double y;
};

struct Transform2D
{
    Vec2 position;
    double rotation_radians;
    double scale;
};

struct Vec3
{
    double x;
    double y;
    double z;
};

struct Transform3D
{
    Vec3 position;
    double scale;
    double rotation_y_radians = 0.0;
};

struct Camera
{
    Vec3 position;
    double focal_length;
    double yaw_radians = 0.0;
    double near_plane = 0.1;
};

struct TriangleMesh3D
{
    Vec3 a;
    Vec3 b;
    Vec3 c;
    Pixel color;
};

struct Mesh3D
{
    std::vector<Vec3> vertices;
    std::vector<int> indices;
    Pixel color;
};

struct LitMesh3D
{
    std::vector<Vec3> vertices;
    std::vector<Vec3> normals;
    std::vector<int> indices;
    Pixel color;
};

struct Vec2Vertex
{
    Vec3 position;
    Vec2 uv;
};

struct TexturedTriangleMesh3D
{
    Vec2Vertex a;
    Vec2Vertex b;
    Vec2Vertex c;
};

struct TexturedMesh3D
{
    std::vector<Vec2Vertex> vertices;
    std::vector<int> indices;
};

struct Texture
{
    int width;
    int height;
    std::vector<Pixel> pixels;
};

struct Mat4
{
    double m[4][4];
};

Vec2 operator+(Vec2 a, Vec2 b)
{
    return Vec2{a.x + b.x, a.y + b.y};
}

Vec2 operator-(Vec2 a, Vec2 b)
{
    return Vec2{a.x - b.x, a.y - b.y};
}

Vec2 operator*(Vec2 value, double scale)
{
    return Vec2{value.x * scale, value.y * scale};
}

Vec2 operator*(double scale, Vec2 value)
{
    return value * scale;
}

Vec3 operator+(Vec3 a, Vec3 b)
{
    return Vec3{a.x + b.x, a.y + b.y, a.z + b.z};
}

Vec3 operator-(Vec3 a, Vec3 b)
{
    return Vec3{a.x - b.x, a.y - b.y, a.z - b.z};
}

Vec3 operator*(Vec3 value, double scale)
{
    return Vec3{value.x * scale, value.y * scale, value.z * scale};
}

Vec3 operator*(double scale, Vec3 value)
{
    return value * scale;
}

double dot(Vec3 a, Vec3 b)
{
    return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}

Vec3 cross(Vec3 a, Vec3 b)
{
    return Vec3{
        (a.y * b.z) - (a.z * b.y),
        (a.z * b.x) - (a.x * b.z),
        (a.x * b.y) - (a.y * b.x),
    };
}

double length(Vec3 value)
{
    return std::sqrt(dot(value, value));
}

Vec3 normalize(Vec3 value)
{
    const double value_length = length(value);
    if (value_length == 0.0)
    {
        return Vec3{0.0, 0.0, 0.0};
    }

    return value * (1.0 / value_length);
}

Pixel scale_pixel(Pixel color, double intensity)
{
    return make_pixel(
        static_cast<int>(std::round(color.red * intensity)),
        static_cast<int>(std::round(color.green * intensity)),
        static_cast<int>(std::round(color.blue * intensity)));
}

Texture make_checker_texture()
{
    constexpr int texture_width = 8;
    constexpr int texture_height = 8;
    Texture texture{texture_width, texture_height, std::vector<Pixel>(texture_width * texture_height)};

    for (int y = 0; y < texture.height; ++y)
    {
        for (int x = 0; x < texture.width; ++x)
        {
            const bool first = ((x / 2) + (y / 2)) % 2 == 0;
            texture.pixels[y * texture.width + x] = first ? make_pixel(245, 245, 245) : make_pixel(45, 55, 70);
        }
    }

    texture.pixels[1 * texture.width + 1] = make_pixel(255, 90, 90);
    texture.pixels[1 * texture.width + 6] = make_pixel(90, 210, 255);
    texture.pixels[6 * texture.width + 1] = make_pixel(255, 220, 90);
    texture.pixels[6 * texture.width + 6] = make_pixel(120, 245, 150);

    return texture;
}

Pixel sample_nearest(const Texture& texture, Vec2 uv)
{
    const double clamped_u = std::clamp(uv.x, 0.0, 1.0);
    const double clamped_v = std::clamp(uv.y, 0.0, 1.0);
    const int x = static_cast<int>(std::round(clamped_u * (texture.width - 1)));
    const int y = static_cast<int>(std::round(clamped_v * (texture.height - 1)));
    return texture.pixels[y * texture.width + x];
}

Mat4 identity_matrix()
{
    return Mat4{{
        {1.0, 0.0, 0.0, 0.0},
        {0.0, 1.0, 0.0, 0.0},
        {0.0, 0.0, 1.0, 0.0},
        {0.0, 0.0, 0.0, 1.0},
    }};
}

Mat4 multiply(Mat4 a, Mat4 b)
{
    Mat4 result{};

    for (int row = 0; row < 4; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            for (int k = 0; k < 4; ++k)
            {
                result.m[row][column] += a.m[row][k] * b.m[k][column];
            }
        }
    }

    return result;
}

Mat4 translation_matrix(Vec3 translation)
{
    Mat4 result = identity_matrix();
    result.m[0][3] = translation.x;
    result.m[1][3] = translation.y;
    result.m[2][3] = translation.z;
    return result;
}

Mat4 scale_matrix(double scale)
{
    Mat4 result = identity_matrix();
    result.m[0][0] = scale;
    result.m[1][1] = scale;
    result.m[2][2] = scale;
    return result;
}

Mat4 rotation_y_matrix(double radians)
{
    Mat4 result = identity_matrix();
    const double cosine = std::cos(radians);
    const double sine = std::sin(radians);

    result.m[0][0] = cosine;
    result.m[0][2] = sine;
    result.m[2][0] = -sine;
    result.m[2][2] = cosine;

    return result;
}

Vec3 transform_point(Mat4 transform, Vec3 point)
{
    const double x =
        (transform.m[0][0] * point.x) +
        (transform.m[0][1] * point.y) +
        (transform.m[0][2] * point.z) +
        transform.m[0][3];
    const double y =
        (transform.m[1][0] * point.x) +
        (transform.m[1][1] * point.y) +
        (transform.m[1][2] * point.z) +
        transform.m[1][3];
    const double z =
        (transform.m[2][0] * point.x) +
        (transform.m[2][1] * point.y) +
        (transform.m[2][2] * point.z) +
        transform.m[2][3];
    const double w =
        (transform.m[3][0] * point.x) +
        (transform.m[3][1] * point.y) +
        (transform.m[3][2] * point.z) +
        transform.m[3][3];

    if (w == 0.0)
    {
        return Vec3{x, y, z};
    }

    return Vec3{x / w, y / w, z / w};
}

Vec3 transform_direction(Mat4 transform, Vec3 direction)
{
    return Vec3{
        (transform.m[0][0] * direction.x) +
            (transform.m[0][1] * direction.y) +
            (transform.m[0][2] * direction.z),
        (transform.m[1][0] * direction.x) +
            (transform.m[1][1] * direction.y) +
            (transform.m[1][2] * direction.z),
        (transform.m[2][0] * direction.x) +
            (transform.m[2][1] * direction.y) +
            (transform.m[2][2] * direction.z),
    };
}

Mat4 matrix_from_transform(Transform3D transform)
{
    return multiply(
        translation_matrix(transform.position),
        multiply(rotation_y_matrix(transform.rotation_y_radians), scale_matrix(transform.scale)));
}

Vec2 rotate(Vec2 value, double radians)
{
    const double cosine = std::cos(radians);
    const double sine = std::sin(radians);

    return Vec2{
        (value.x * cosine) - (value.y * sine),
        (value.x * sine) + (value.y * cosine),
    };
}

Vec2 transform_point(Transform2D transform, Vec2 local_point)
{
    return transform.position + rotate(local_point * transform.scale, transform.rotation_radians);
}

Vec3 transform_point(Transform3D transform, Vec3 local_point)
{
    return transform_point(matrix_from_transform(transform), local_point);
}

Vec2 project_point(Vec3 point, double focal_length, Vec2 screen_center)
{
    const double perspective_scale = focal_length / point.z;
    return Vec2{
        screen_center.x + (point.x * perspective_scale),
        screen_center.y - (point.y * perspective_scale),
    };
}

Vec3 world_to_camera(Camera camera, Vec3 world_point)
{
    const Vec3 translated = world_point - camera.position;
    return transform_point(rotation_y_matrix(-camera.yaw_radians), translated);
}

Point to_point(Vec2 value)
{
    return Point{
        static_cast<int>(std::round(value.x)),
        static_cast<int>(std::round(value.y)),
    };
}

struct SamplePoint
{
    double x;
    double y;
};

struct RasterBounds
{
    int min_x;
    int max_x;
    int min_y;
    int max_y;
};

struct ScreenVertex
{
    Point position;
    Pixel color;
    double depth;
};

enum class DepthCompare
{
    Less,
};

struct DepthState
{
    DepthCompare compare = DepthCompare::Less;
    double clear_depth = std::numeric_limits<double>::infinity();
};

bool passes_depth_test(double incoming_depth, double stored_depth, DepthCompare compare)
{
    switch (compare)
    {
    case DepthCompare::Less:
        return incoming_depth < stored_depth;
    }

    return false;
}

struct Image
{
    int width;
    int height;
    std::vector<Pixel> pixels;

    Image(int image_width, int image_height)
        : width(image_width),
          height(image_height),
          pixels(image_width * image_height)
    {
    }

    int pixel_index(int x, int y) const
    {
        return y * width + x;
    }

    bool contains(int x, int y) const
    {
        return x >= 0 && x < width && y >= 0 && y < height;
    }

    void clear(Pixel pixel)
    {
        std::fill(pixels.begin(), pixels.end(), pixel);
    }

    void set_pixel(int x, int y, Pixel pixel)
    {
        if (!contains(x, y))
        {
            return;
        }

        pixels[pixel_index(x, y)] = pixel;
    }

    const Pixel& get_pixel(int x, int y) const
    {
        return pixels[pixel_index(x, y)];
    }
};

struct Framebuffer
{
    Image color;
    std::vector<double> depth_buffer;
    DepthState depth_state;

    Framebuffer(int image_width, int image_height)
        : color(image_width, image_height),
          depth_buffer(image_width * image_height, DepthState{}.clear_depth),
          depth_state()
    {
    }

    int width() const
    {
        return color.width;
    }

    int height() const
    {
        return color.height;
    }

    void clear(Pixel pixel)
    {
        color.clear(pixel);
        std::fill(depth_buffer.begin(), depth_buffer.end(), depth_state.clear_depth);
    }

    double depth_at(int x, int y) const
    {
        return depth_buffer[color.pixel_index(x, y)];
    }

    void write_pixel_depth_tested(int x, int y, double depth, Pixel pixel)
    {
        if (!color.contains(x, y))
        {
            return;
        }

        const int index = color.pixel_index(x, y);
        if (!passes_depth_test(depth, depth_buffer[index], depth_state.compare))
        {
            return;
        }

        depth_buffer[index] = depth;
        color.pixels[index] = pixel;
    }
};

struct RenderContext
{
    Framebuffer& target;
    Camera camera;
    Vec2 screen_center;
};

struct RasterStats
{
    int bounding_box_pixels = 0;
    int covered_pixels = 0;
};

bool write_ppm(const char* file_name, const Image& source)
{
    std::ofstream image(file_name);
    if (!image)
    {
        return false;
    }

    image << "P3\n";
    image << source.width << ' ' << source.height << "\n";
    image << "255\n";

    for (int y = 0; y < source.height; ++y)
    {
        for (int x = 0; x < source.width; ++x)
        {
            const Pixel& pixel = source.get_pixel(x, y);
            image << pixel.red << ' ' << pixel.green << ' ' << pixel.blue << '\n';
        }
    }

    return true;
}

void write_u16_le(std::ofstream& output, std::uint16_t value)
{
    output.put(static_cast<char>(value & 0xFF));
    output.put(static_cast<char>((value >> 8) & 0xFF));
}

void write_u32_le(std::ofstream& output, std::uint32_t value)
{
    output.put(static_cast<char>(value & 0xFF));
    output.put(static_cast<char>((value >> 8) & 0xFF));
    output.put(static_cast<char>((value >> 16) & 0xFF));
    output.put(static_cast<char>((value >> 24) & 0xFF));
}

void write_i32_le(std::ofstream& output, std::int32_t value)
{
    write_u32_le(output, static_cast<std::uint32_t>(value));
}

bool write_bmp(const char* file_name, const Image& source)
{
    std::ofstream image(file_name, std::ios::binary);
    if (!image)
    {
        return false;
    }

    constexpr std::uint32_t file_header_size = 14;
    constexpr std::uint32_t info_header_size = 40;
    constexpr std::uint16_t bits_per_pixel = 24;

    const std::uint32_t row_stride = static_cast<std::uint32_t>(((source.width * 3) + 3) & ~3);
    const std::uint32_t pixel_data_size = row_stride * static_cast<std::uint32_t>(source.height);
    const std::uint32_t pixel_data_offset = file_header_size + info_header_size;
    const std::uint32_t file_size = pixel_data_offset + pixel_data_size;

    image.put('B');
    image.put('M');
    write_u32_le(image, file_size);
    write_u16_le(image, 0);
    write_u16_le(image, 0);
    write_u32_le(image, pixel_data_offset);

    write_u32_le(image, info_header_size);
    write_i32_le(image, source.width);
    write_i32_le(image, -source.height);
    write_u16_le(image, 1);
    write_u16_le(image, bits_per_pixel);
    write_u32_le(image, 0);
    write_u32_le(image, pixel_data_size);
    write_i32_le(image, 2835);
    write_i32_le(image, 2835);
    write_u32_le(image, 0);
    write_u32_le(image, 0);

    const std::vector<char> padding(row_stride - static_cast<std::uint32_t>(source.width * 3), 0);

    for (int y = 0; y < source.height; ++y)
    {
        for (int x = 0; x < source.width; ++x)
        {
            const Pixel& pixel = source.get_pixel(x, y);
            image.put(static_cast<char>(pixel.blue));
            image.put(static_cast<char>(pixel.green));
            image.put(static_cast<char>(pixel.red));
        }

        image.write(padding.data(), static_cast<std::streamsize>(padding.size()));
    }

    return true;
}

bool write_image_outputs(const char* ppm_file_name, const char* bmp_file_name, const Image& source)
{
    if (!write_ppm(ppm_file_name, source))
    {
        std::cerr << "Failed to create " << ppm_file_name << '\n';
        return false;
    }

    std::cout << "Wrote " << ppm_file_name << '\n';

    if (!write_bmp(bmp_file_name, source))
    {
        std::cerr << "Failed to create " << bmp_file_name << '\n';
        return false;
    }

    std::cout << "Wrote " << bmp_file_name << '\n';
    return true;
}

void fill_gradient(Image& target)
{
    for (int y = 0; y < target.height; ++y)
    {
        for (int x = 0; x < target.width; ++x)
        {
            const int red = target.width <= 1 ? 0 : (x * 255) / (target.width - 1);
            const int green = target.height <= 1 ? 0 : (y * 255) / (target.height - 1);
            target.set_pixel(x, y, make_pixel(red, green, 64));
        }
    }
}

void draw_rectangle(Image& target, int left, int top, int rectangle_width, int rectangle_height, Pixel color)
{
    for (int y = top; y < top + rectangle_height; ++y)
    {
        for (int x = left; x < left + rectangle_width; ++x)
        {
            target.set_pixel(x, y, color);
        }
    }
}

void draw_gradient_rectangle(Image& target, int left, int top, int rectangle_width, int rectangle_height)
{
    for (int y = top; y < top + rectangle_height; ++y)
    {
        for (int x = left; x < left + rectangle_width; ++x)
        {
            const int local_x = x - left;
            const int local_y = y - top;
            const int red = rectangle_width <= 1 ? 0 : (local_x * 255) / (rectangle_width - 1);
            const int green = rectangle_height <= 1 ? 0 : (local_y * 255) / (rectangle_height - 1);
            target.set_pixel(x, y, make_pixel(red, green, 80));
        }
    }
}

void draw_checkerboard(
    Image& target,
    int left,
    int top,
    int rectangle_width,
    int rectangle_height,
    int cell_size,
    Pixel first,
    Pixel second)
{
    for (int y = top; y < top + rectangle_height; ++y)
    {
        for (int x = left; x < left + rectangle_width; ++x)
        {
            const int cell_x = (x - left) / cell_size;
            const int cell_y = (y - top) / cell_size;
            const bool use_first = ((cell_x + cell_y) % 2) == 0;
            target.set_pixel(x, y, use_first ? first : second);
        }
    }
}

void draw_color_bars(Image& target, int left, int top, int rectangle_width, int rectangle_height)
{
    constexpr int bar_count = 8;
    const Pixel bars[bar_count]{
        make_pixel(255, 255, 255),
        make_pixel(255, 255, 0),
        make_pixel(0, 255, 255),
        make_pixel(0, 255, 0),
        make_pixel(255, 0, 255),
        make_pixel(255, 0, 0),
        make_pixel(0, 0, 255),
        make_pixel(0, 0, 0),
    };

    for (int bar = 0; bar < bar_count; ++bar)
    {
        const int bar_left = left + (bar * rectangle_width) / bar_count;
        const int next_bar_left = left + ((bar + 1) * rectangle_width) / bar_count;
        draw_rectangle(target, bar_left, top, next_bar_left - bar_left, rectangle_height, bars[bar]);
    }
}

void draw_channel_test(Image& target, int left, int top, int rectangle_width, int rectangle_height)
{
    const int row_height = rectangle_height / 3;
    draw_rectangle(target, left, top, rectangle_width, row_height, make_pixel(255, 0, 0));
    draw_rectangle(target, left, top + row_height, rectangle_width, row_height, make_pixel(0, 255, 0));
    draw_rectangle(target, left, top + (2 * row_height), rectangle_width, rectangle_height - (2 * row_height), make_pixel(0, 0, 255));
}

void draw_border(Image& target, Pixel color)
{
    draw_rectangle(target, 0, 0, target.width, 1, color);
    draw_rectangle(target, 0, target.height - 1, target.width, 1, color);
    draw_rectangle(target, 0, 0, 1, target.height, color);
    draw_rectangle(target, target.width - 1, 0, 1, target.height, color);
}

void draw_grid(Image& target, int spacing, Pixel color)
{
    for (int x = 0; x < target.width; x += spacing)
    {
        draw_rectangle(target, x, 0, 1, target.height, color);
    }

    for (int y = 0; y < target.height; y += spacing)
    {
        draw_rectangle(target, 0, y, target.width, 1, color);
    }
}

void draw_circle(Image& target, int center_x, int center_y, int radius, Pixel color)
{
    const int radius_squared = radius * radius;

    for (int y = center_y - radius; y <= center_y + radius; ++y)
    {
        for (int x = center_x - radius; x <= center_x + radius; ++x)
        {
            const int delta_x = x - center_x;
            const int delta_y = y - center_y;
            const int distance_squared = delta_x * delta_x + delta_y * delta_y;

            if (distance_squared <= radius_squared)
            {
                target.set_pixel(x, y, color);
            }
        }
    }
}

double edge_function(Point start, Point end, SamplePoint sample)
{
    return (sample.x - start.x) * (end.y - start.y) - (sample.y - start.y) * (end.x - start.x);
}

int edge_function(Point start, Point end, Point sample)
{
    return (sample.x - start.x) * (end.y - start.y) - (sample.y - start.y) * (end.x - start.x);
}

bool is_top_left_edge(Point start, Point end)
{
    const int delta_x = end.x - start.x;
    const int delta_y = end.y - start.y;
    return delta_y > 0 || (delta_y == 0 && delta_x < 0);
}

bool edge_covers_sample(double edge_value, bool inclusive_edge)
{
    return edge_value > 0.0 || (edge_value == 0.0 && inclusive_edge);
}

bool compute_triangle_bounds(int width, int height, Point a, Point b, Point c, RasterBounds& bounds)
{
    const int unclipped_min_x = std::min(std::min(a.x, b.x), c.x);
    const int unclipped_max_x = std::max(std::max(a.x, b.x), c.x);
    const int unclipped_min_y = std::min(std::min(a.y, b.y), c.y);
    const int unclipped_max_y = std::max(std::max(a.y, b.y), c.y);

    if (unclipped_max_x < 0 || unclipped_min_x >= width ||
        unclipped_max_y < 0 || unclipped_min_y >= height)
    {
        return false;
    }

    bounds = RasterBounds{
        std::max(0, unclipped_min_x),
        std::min(width - 1, unclipped_max_x),
        std::max(0, unclipped_min_y),
        std::min(height - 1, unclipped_max_y),
    };

    return true;
}

template <typename ShadePixel>
void rasterize_triangle_pixels(
    int width,
    int height,
    Point a,
    Point b,
    Point c,
    ShadePixel shade_pixel,
    RasterStats* stats = nullptr)
{
    if (edge_function(a, b, c) < 0)
    {
        std::swap(b, c);
    }

    const int signed_double_area = edge_function(a, b, c);

    if (signed_double_area == 0)
    {
        return;
    }

    RasterBounds bounds{};
    if (!compute_triangle_bounds(width, height, a, b, c, bounds))
    {
        return;
    }

    for (int y = bounds.min_y; y <= bounds.max_y; ++y)
    {
        for (int x = bounds.min_x; x <= bounds.max_x; ++x)
        {
            if (stats != nullptr)
            {
                ++stats->bounding_box_pixels;
            }

            const SamplePoint sample{x + 0.5, y + 0.5};
            const double edge_ab = edge_function(a, b, sample);
            const double edge_bc = edge_function(b, c, sample);
            const double edge_ca = edge_function(c, a, sample);

            if (edge_covers_sample(edge_ab, is_top_left_edge(a, b)) &&
                edge_covers_sample(edge_bc, is_top_left_edge(b, c)) &&
                edge_covers_sample(edge_ca, is_top_left_edge(c, a)))
            {
                const double weight_a = edge_bc / signed_double_area;
                const double weight_b = edge_ca / signed_double_area;
                const double weight_c = edge_ab / signed_double_area;

                if (stats != nullptr)
                {
                    ++stats->covered_pixels;
                }

                shade_pixel(x, y, weight_a, weight_b, weight_c);
            }
        }
    }
}

void draw_triangle(Image& target, Point a, Point b, Point c, Pixel color)
{
    rasterize_triangle_pixels(
        target.width,
        target.height,
        a,
        b,
        c,
        [&](int x, int y, double, double, double)
        {
            target.set_pixel(x, y, color);
        });
}

Pixel blend_pixels(Pixel a, Pixel b, Pixel c, double weight_a, double weight_b, double weight_c)
{
    return make_pixel(
        static_cast<int>(std::round(a.red * weight_a + b.red * weight_b + c.red * weight_c)),
        static_cast<int>(std::round(a.green * weight_a + b.green * weight_b + c.green * weight_c)),
        static_cast<int>(std::round(a.blue * weight_a + b.blue * weight_b + c.blue * weight_c)));
}

double blend_depth(double a, double b, double c, double weight_a, double weight_b, double weight_c)
{
    return a * weight_a + b * weight_b + c * weight_c;
}

Pixel make_depth_debug_pixel(double depth)
{
    if (!std::isfinite(depth))
    {
        return make_pixel(0, 0, 0);
    }

    const double clamped_depth = std::clamp(depth, 0.0, 1.0);
    const int gray = static_cast<int>(std::round((1.0 - clamped_depth) * 255.0));
    return make_pixel(gray, gray, gray);
}

Image make_depth_debug_image(const Framebuffer& source)
{
    Image depth_image(source.width(), source.height());

    for (int y = 0; y < source.height(); ++y)
    {
        for (int x = 0; x < source.width(); ++x)
        {
            depth_image.set_pixel(x, y, make_depth_debug_pixel(source.depth_at(x, y)));
        }
    }

    return depth_image;
}

void draw_triangle_gradient(Framebuffer& target, ScreenVertex a, ScreenVertex b, ScreenVertex c)
{
    if (edge_function(a.position, b.position, c.position) < 0)
    {
        std::swap(b, c);
    }

    rasterize_triangle_pixels(
        target.width(),
        target.height(),
        a.position,
        b.position,
        c.position,
        [&](int x, int y, double weight_a, double weight_b, double weight_c)
        {
            const double depth = blend_depth(a.depth, b.depth, c.depth, weight_a, weight_b, weight_c);

            target.write_pixel_depth_tested(
                x,
                y,
                depth,
                blend_pixels(a.color, b.color, c.color, weight_a, weight_b, weight_c));
        });
}

void draw_line(Image& target, int start_x, int start_y, int end_x, int end_y, Pixel color)
{
    const int delta_x = end_x - start_x;
    const int delta_y = end_y - start_y;
    const int steps = std::max(std::abs(delta_x), std::abs(delta_y));

    if (steps == 0)
    {
        target.set_pixel(start_x, start_y, color);
        return;
    }

    for (int step = 0; step <= steps; ++step)
    {
        const double t = static_cast<double>(step) / steps;
        const int x = static_cast<int>(std::round(start_x + delta_x * t));
        const int y = static_cast<int>(std::round(start_y + delta_y * t));

        target.set_pixel(x, y, color);
    }
}

void draw_primitive_diagnostics_image(Image& target)
{
    target.clear(make_pixel(12, 14, 18));

    draw_grid(target, 16, make_pixel(32, 36, 44));
    draw_border(target, make_pixel(240, 240, 240));
    draw_line(target, 0, target.height / 2, target.width - 1, target.height / 2, make_pixel(120, 180, 255));
    draw_line(target, target.width / 2, 0, target.width / 2, target.height - 1, make_pixel(120, 180, 255));

    draw_line(target, 8, 8, 247, 72, make_pixel(255, 220, 60));
    draw_line(target, 8, 80, 247, 24, make_pixel(255, 110, 90));
    draw_line(target, 20, 232, 236, 148, make_pixel(160, 255, 120));

    draw_rectangle(target, 24, 104, 48, 32, make_pixel(255, 80, 120));
    draw_rectangle(target, 88, 104, 64, 40, make_pixel(70, 210, 255));
    draw_rectangle(target, -16, 168, 56, 40, make_pixel(255, 160, 64));
    draw_rectangle(target, 216, 168, 56, 40, make_pixel(170, 120, 255));

    draw_circle(target, 184, 124, 28, make_pixel(120, 255, 170));
    draw_circle(target, 204, 204, 36, make_pixel(255, 90, 210));
    draw_circle(target, -6, 36, 30, make_pixel(90, 180, 255));

    draw_rectangle(target, 126, 126, 5, 5, make_pixel(255, 255, 255));
    draw_rectangle(target, 30, 30, 3, 3, make_pixel(255, 255, 255));
    draw_rectangle(target, 224, 224, 3, 3, make_pixel(255, 255, 255));
}

void draw_triangle_baseline_image(Framebuffer& target)
{
    target.clear(make_pixel(10, 12, 18));

    draw_grid(target.color, 16, make_pixel(28, 32, 42));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_triangle(
        target.color,
        Point{24, 32},
        Point{104, 48},
        Point{52, 136},
        make_pixel(255, 100, 80));

    draw_triangle_gradient(
        target,
        ScreenVertex{Point{138, 28}, make_pixel(255, 40, 40), 0.4},
        ScreenVertex{Point{224, 72}, make_pixel(40, 255, 80), 0.4},
        ScreenVertex{Point{156, 150}, make_pixel(80, 120, 255), 0.4});

    draw_triangle_gradient(
        target,
        ScreenVertex{Point{36, 224}, make_pixel(255, 220, 60), 0.7},
        ScreenVertex{Point{132, 116}, make_pixel(255, 80, 180), 0.7},
        ScreenVertex{Point{220, 224}, make_pixel(80, 180, 255), 0.7});

    draw_triangle_gradient(
        target,
        ScreenVertex{Point{78, 210}, make_pixel(70, 255, 170), 0.2},
        ScreenVertex{Point{150, 132}, make_pixel(120, 255, 220), 0.2},
        ScreenVertex{Point{238, 206}, make_pixel(60, 140, 255), 0.2});
}

ScreenVertex make_screen_vertex(int x, int y, Pixel color, double depth)
{
    return ScreenVertex{Point{x, y}, color, depth};
}

ScreenVertex make_screen_vertex(Vec2 position, Pixel color, double depth)
{
    return ScreenVertex{to_point(position), color, depth};
}

void draw_flat_triangle(Framebuffer& target, Point a, Point b, Point c, Pixel color, double depth)
{
    draw_triangle_gradient(
        target,
        ScreenVertex{a, color, depth},
        ScreenVertex{b, color, depth},
        ScreenVertex{c, color, depth});
}

void draw_flat_triangle(Framebuffer& target, Vec2 a, Vec2 b, Vec2 c, Pixel color, double depth)
{
    draw_flat_triangle(target, to_point(a), to_point(b), to_point(c), color, depth);
}

void draw_mesh_triangle(
    Framebuffer& target,
    TriangleMesh3D mesh,
    Mat4 model_matrix,
    double focal_length,
    Vec2 screen_center)
{
    const Vec3 world_a = transform_point(model_matrix, mesh.a);
    const Vec3 world_b = transform_point(model_matrix, mesh.b);
    const Vec3 world_c = transform_point(model_matrix, mesh.c);

    draw_triangle_gradient(
        target,
        make_screen_vertex(project_point(world_a, focal_length, screen_center), mesh.color, world_a.z),
        make_screen_vertex(project_point(world_b, focal_length, screen_center), mesh.color, world_b.z),
        make_screen_vertex(project_point(world_c, focal_length, screen_center), mesh.color, world_c.z));
}

void draw_mesh_triangle(
    Framebuffer& target,
    TriangleMesh3D mesh,
    Mat4 model_matrix,
    Camera camera,
    Vec2 screen_center)
{
    const Vec3 world_a = transform_point(model_matrix, mesh.a);
    const Vec3 world_b = transform_point(model_matrix, mesh.b);
    const Vec3 world_c = transform_point(model_matrix, mesh.c);

    const Vec3 camera_a = world_to_camera(camera, world_a);
    const Vec3 camera_b = world_to_camera(camera, world_b);
    const Vec3 camera_c = world_to_camera(camera, world_c);

    if (camera_a.z <= camera.near_plane || camera_b.z <= camera.near_plane || camera_c.z <= camera.near_plane)
    {
        return;
    }

    draw_triangle_gradient(
        target,
        make_screen_vertex(project_point(camera_a, camera.focal_length, screen_center), mesh.color, camera_a.z),
        make_screen_vertex(project_point(camera_b, camera.focal_length, screen_center), mesh.color, camera_b.z),
        make_screen_vertex(project_point(camera_c, camera.focal_length, screen_center), mesh.color, camera_c.z));
}

void draw_indexed_mesh(
    Framebuffer& target,
    const Mesh3D& mesh,
    Mat4 model_matrix,
    Camera camera,
    Vec2 screen_center)
{
    for (int index = 0; index + 2 < static_cast<int>(mesh.indices.size()); index += 3)
    {
        const int index_a = mesh.indices[index];
        const int index_b = mesh.indices[index + 1];
        const int index_c = mesh.indices[index + 2];

        const TriangleMesh3D triangle{
            mesh.vertices[index_a],
            mesh.vertices[index_b],
            mesh.vertices[index_c],
            mesh.color,
        };

        draw_mesh_triangle(target, triangle, model_matrix, camera, screen_center);
    }
}

void draw_indexed_mesh(RenderContext context, const Mesh3D& mesh, Mat4 model_matrix)
{
    draw_indexed_mesh(context.target, mesh, model_matrix, context.camera, context.screen_center);
}

void draw_indexed_mesh_flat_lit(
    Framebuffer& target,
    const Mesh3D& mesh,
    Mat4 model_matrix,
    Camera camera,
    Vec2 screen_center,
    Vec3 light_direction)
{
    const Vec3 light = normalize(light_direction);

    for (int index = 0; index + 2 < static_cast<int>(mesh.indices.size()); index += 3)
    {
        const int index_a = mesh.indices[index];
        const int index_b = mesh.indices[index + 1];
        const int index_c = mesh.indices[index + 2];

        const Vec3 world_a = transform_point(model_matrix, mesh.vertices[index_a]);
        const Vec3 world_b = transform_point(model_matrix, mesh.vertices[index_b]);
        const Vec3 world_c = transform_point(model_matrix, mesh.vertices[index_c]);
        const Vec3 normal = normalize(cross(world_b - world_a, world_c - world_a));
        const double diffuse = std::max(0.0, dot(normal, light));
        const double ambient = 0.18;
        const Pixel shaded_color = scale_pixel(mesh.color, ambient + ((1.0 - ambient) * diffuse));

        const TriangleMesh3D triangle{
            mesh.vertices[index_a],
            mesh.vertices[index_b],
            mesh.vertices[index_c],
            shaded_color,
        };

        draw_mesh_triangle(target, triangle, model_matrix, camera, screen_center);
    }
}

Pixel shade_with_normal(Pixel base_color, Vec3 normal, Vec3 light_direction)
{
    const double diffuse = std::max(0.0, dot(normalize(normal), normalize(light_direction)));
    constexpr double ambient = 0.18;
    return scale_pixel(base_color, ambient + ((1.0 - ambient) * diffuse));
}

void draw_indexed_mesh_vertex_lit(
    Framebuffer& target,
    const LitMesh3D& mesh,
    Mat4 model_matrix,
    Camera camera,
    Vec2 screen_center,
    Vec3 light_direction)
{
    for (int index = 0; index + 2 < static_cast<int>(mesh.indices.size()); index += 3)
    {
        const int index_a = mesh.indices[index];
        const int index_b = mesh.indices[index + 1];
        const int index_c = mesh.indices[index + 2];

        const Vec3 world_a = transform_point(model_matrix, mesh.vertices[index_a]);
        const Vec3 world_b = transform_point(model_matrix, mesh.vertices[index_b]);
        const Vec3 world_c = transform_point(model_matrix, mesh.vertices[index_c]);

        const Vec3 camera_a = world_to_camera(camera, world_a);
        const Vec3 camera_b = world_to_camera(camera, world_b);
        const Vec3 camera_c = world_to_camera(camera, world_c);

        if (camera_a.z <= camera.near_plane || camera_b.z <= camera.near_plane || camera_c.z <= camera.near_plane)
        {
            continue;
        }

        const Pixel color_a = shade_with_normal(
            mesh.color,
            transform_direction(model_matrix, mesh.normals[index_a]),
            light_direction);
        const Pixel color_b = shade_with_normal(
            mesh.color,
            transform_direction(model_matrix, mesh.normals[index_b]),
            light_direction);
        const Pixel color_c = shade_with_normal(
            mesh.color,
            transform_direction(model_matrix, mesh.normals[index_c]),
            light_direction);

        draw_triangle_gradient(
            target,
            ScreenVertex{to_point(project_point(camera_a, camera.focal_length, screen_center)), color_a, camera_a.z},
            ScreenVertex{to_point(project_point(camera_b, camera.focal_length, screen_center)), color_b, camera_b.z},
            ScreenVertex{to_point(project_point(camera_c, camera.focal_length, screen_center)), color_c, camera_c.z});
    }
}

void draw_textured_triangle(
    Framebuffer& target,
    TexturedTriangleMesh3D mesh,
    Mat4 model_matrix,
    Camera camera,
    Vec2 screen_center,
    const Texture& texture)
{
    const Vec3 world_a = transform_point(model_matrix, mesh.a.position);
    const Vec3 world_b = transform_point(model_matrix, mesh.b.position);
    const Vec3 world_c = transform_point(model_matrix, mesh.c.position);

    const Vec3 camera_a = world_to_camera(camera, world_a);
    const Vec3 camera_b = world_to_camera(camera, world_b);
    const Vec3 camera_c = world_to_camera(camera, world_c);

    if (camera_a.z <= camera.near_plane || camera_b.z <= camera.near_plane || camera_c.z <= camera.near_plane)
    {
        return;
    }

    const Point screen_a = to_point(project_point(camera_a, camera.focal_length, screen_center));
    const Point screen_b = to_point(project_point(camera_b, camera.focal_length, screen_center));
    const Point screen_c = to_point(project_point(camera_c, camera.focal_length, screen_center));

    rasterize_triangle_pixels(
        target.width(),
        target.height(),
        screen_a,
        screen_b,
        screen_c,
        [&](int x, int y, double weight_a, double weight_b, double weight_c)
        {
            const Vec2 uv{
                (mesh.a.uv.x * weight_a) + (mesh.b.uv.x * weight_b) + (mesh.c.uv.x * weight_c),
                (mesh.a.uv.y * weight_a) + (mesh.b.uv.y * weight_b) + (mesh.c.uv.y * weight_c),
            };
            const double depth = (camera_a.z * weight_a) + (camera_b.z * weight_b) + (camera_c.z * weight_c);
            target.write_pixel_depth_tested(x, y, depth, sample_nearest(texture, uv));
        });
}

void draw_textured_mesh(
    Framebuffer& target,
    const TexturedMesh3D& mesh,
    Mat4 model_matrix,
    Camera camera,
    Vec2 screen_center,
    const Texture& texture)
{
    for (int index = 0; index + 2 < static_cast<int>(mesh.indices.size()); index += 3)
    {
        const TexturedTriangleMesh3D triangle{
            mesh.vertices[mesh.indices[index]],
            mesh.vertices[mesh.indices[index + 1]],
            mesh.vertices[mesh.indices[index + 2]],
        };

        draw_textured_triangle(target, triangle, model_matrix, camera, screen_center, texture);
    }
}

void draw_textured_mesh(RenderContext context, const TexturedMesh3D& mesh, Mat4 model_matrix, const Texture& texture)
{
    draw_textured_mesh(context.target, mesh, model_matrix, context.camera, context.screen_center, texture);
}

void draw_rasterization_rules_image(Framebuffer& target)
{
    target.clear(make_pixel(11, 13, 18));

    draw_grid(target.color, 16, make_pixel(30, 35, 44));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_flat_triangle(
        target,
        Point{28, 32},
        Point{28, 128},
        Point{124, 32},
        make_pixel(240, 70, 70),
        0.4);
    draw_flat_triangle(
        target,
        Point{124, 32},
        Point{28, 128},
        Point{124, 128},
        make_pixel(70, 210, 120),
        0.4);

    draw_triangle_gradient(
        target,
        make_screen_vertex(150, 32, make_pixel(255, 220, 70), 0.45),
        make_screen_vertex(228, 45, make_pixel(255, 80, 120), 0.45),
        make_screen_vertex(154, 60, make_pixel(90, 180, 255), 0.45));
    draw_triangle_gradient(
        target,
        make_screen_vertex(156, 75, make_pixel(90, 255, 200), 0.45),
        make_screen_vertex(232, 92, make_pixel(80, 150, 255), 0.45),
        make_screen_vertex(160, 103, make_pixel(250, 250, 110), 0.45));

    draw_flat_triangle(
        target,
        Point{-28, 154},
        Point{76, 134},
        Point{40, 230},
        make_pixel(80, 170, 255),
        0.35);
    draw_flat_triangle(
        target,
        Point{190, 142},
        Point{286, 174},
        Point{214, 236},
        make_pixel(255, 150, 70),
        0.35);

    draw_rectangle(target.color, 91, 181, 74, 30, make_pixel(35, 40, 50));
    draw_flat_triangle(
        target,
        Point{96, 190},
        Point{132, 190},
        Point{164, 190},
        make_pixel(255, 80, 220),
        0.2);
    draw_rectangle(target.color, 96, 188, 3, 5, make_pixel(255, 255, 255));
    draw_rectangle(target.color, 131, 188, 3, 5, make_pixel(255, 255, 255));
    draw_rectangle(target.color, 163, 188, 3, 5, make_pixel(255, 255, 255));
}

void draw_clipping_rejection_image(Framebuffer& target)
{
    target.clear(make_pixel(10, 12, 17));

    draw_grid(target.color, 16, make_pixel(28, 33, 42));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_flat_triangle(
        target,
        Point{-56, 26},
        Point{80, 4},
        Point{24, 104},
        make_pixel(90, 180, 255),
        0.45);
    draw_flat_triangle(
        target,
        Point{176, -42},
        Point{246, 58},
        Point{132, 42},
        make_pixel(255, 215, 85),
        0.45);
    draw_flat_triangle(
        target,
        Point{224, 112},
        Point{312, 164},
        Point{218, 238},
        make_pixel(255, 130, 80),
        0.45);
    draw_flat_triangle(
        target,
        Point{40, 216},
        Point{132, 282},
        Point{156, 172},
        make_pixel(105, 235, 145),
        0.45);

    draw_triangle_gradient(
        target,
        make_screen_vertex(88, 92, make_pixel(255, 80, 120), 0.3),
        make_screen_vertex(178, 106, make_pixel(100, 230, 255), 0.3),
        make_screen_vertex(116, 178, make_pixel(235, 245, 110), 0.3));

    draw_flat_triangle(
        target,
        Point{-180, 112},
        Point{-120, 180},
        Point{-210, 210},
        make_pixel(255, 255, 255),
        0.1);
    draw_flat_triangle(
        target,
        Point{272, 24},
        Point{340, 80},
        Point{288, 130},
        make_pixel(255, 255, 255),
        0.1);
}

void draw_triangle_pipeline_image(Framebuffer& target)
{
    target.clear(make_pixel(10, 12, 18));

    draw_grid(target.color, 16, make_pixel(28, 33, 42));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_triangle(
        target.color,
        Point{26, 28},
        Point{112, 48},
        Point{58, 136},
        make_pixel(245, 95, 85));

    draw_triangle_gradient(
        target,
        make_screen_vertex(148, 28, make_pixel(255, 70, 70), 0.5),
        make_screen_vertex(232, 70, make_pixel(80, 245, 110), 0.5),
        make_screen_vertex(166, 144, make_pixel(80, 130, 255), 0.5));

    draw_triangle_gradient(
        target,
        make_screen_vertex(42, 226, make_pixel(255, 220, 80), 0.7),
        make_screen_vertex(132, 144, make_pixel(255, 100, 210), 0.7),
        make_screen_vertex(220, 226, make_pixel(90, 190, 255), 0.7));
    draw_triangle_gradient(
        target,
        make_screen_vertex(82, 214, make_pixel(80, 255, 180), 0.25),
        make_screen_vertex(150, 154, make_pixel(130, 255, 235), 0.25),
        make_screen_vertex(214, 206, make_pixel(70, 145, 255), 0.25));
}

void draw_depth_buffering_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_triangle_gradient(
        target,
        make_screen_vertex(50, 196, make_pixel(255, 90, 120), 0.25),
        make_screen_vertex(126, 42, make_pixel(255, 230, 90), 0.25),
        make_screen_vertex(204, 196, make_pixel(90, 220, 255), 0.25));

    draw_triangle_gradient(
        target,
        make_screen_vertex(26, 58, make_pixel(70, 120, 255), 0.78),
        make_screen_vertex(234, 74, make_pixel(70, 255, 160), 0.78),
        make_screen_vertex(130, 226, make_pixel(170, 120, 255), 0.78));

    draw_triangle_gradient(
        target,
        make_screen_vertex(36, 238, make_pixel(255, 255, 255), 0.95),
        make_screen_vertex(220, 230, make_pixel(255, 255, 255), 0.55),
        make_screen_vertex(132, 122, make_pixel(255, 255, 255), 0.05));
}

void draw_depth_compare_rules_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_rectangle(target.color, 8, 8, 74, 240, make_pixel(18, 21, 28));
    draw_rectangle(target.color, 91, 8, 74, 240, make_pixel(18, 21, 28));
    draw_rectangle(target.color, 174, 8, 74, 240, make_pixel(18, 21, 28));

    draw_flat_triangle(
        target,
        Point{14, 42},
        Point{76, 122},
        Point{14, 202},
        make_pixel(245, 80, 80),
        0.5);
    draw_flat_triangle(
        target,
        Point{14, 42},
        Point{76, 122},
        Point{14, 202},
        make_pixel(80, 220, 120),
        0.5);

    draw_flat_triangle(
        target,
        Point{103, 50},
        Point{155, 122},
        Point{101, 194},
        make_pixel(70, 120, 255),
        0.75);
    draw_flat_triangle(
        target,
        Point{153, 50},
        Point{103, 122},
        Point{155, 194},
        make_pixel(255, 215, 80),
        0.25);

    draw_flat_triangle(
        target,
        Point{186, 50},
        Point{238, 122},
        Point{184, 194},
        make_pixel(255, 120, 210),
        0.25);
    draw_flat_triangle(
        target,
        Point{236, 50},
        Point{186, 122},
        Point{238, 194},
        make_pixel(90, 220, 255),
        0.75);
}

void draw_depth_range_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_border(target.color, make_pixel(235, 235, 235));

    draw_triangle_gradient(
        target,
        make_screen_vertex(20, 206, make_pixel(255, 255, 255), 0.0),
        make_screen_vertex(76, 42, make_pixel(255, 255, 255), 0.5),
        make_screen_vertex(132, 206, make_pixel(255, 255, 255), 1.0));

    draw_triangle_gradient(
        target,
        make_screen_vertex(144, 74, make_pixel(255, 120, 120), -0.25),
        make_screen_vertex(236, 74, make_pixel(120, 220, 255), -0.25),
        make_screen_vertex(190, 146, make_pixel(255, 245, 120), -0.25));

    draw_triangle_gradient(
        target,
        make_screen_vertex(144, 176, make_pixel(255, 120, 220), 1.25),
        make_screen_vertex(236, 176, make_pixel(120, 255, 180), 1.25),
        make_screen_vertex(190, 236, make_pixel(140, 170, 255), 1.25));
}

void draw_vec2_transform_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    const Vec2 local_a{0.0, -42.0};
    const Vec2 local_b{-36.0, 32.0};
    const Vec2 local_c{38.0, 32.0};

    const Vec2 origin{128.0, 128.0};
    const Vec2 left_offset{-72.0, -8.0};
    const Vec2 right_offset{72.0, -8.0};
    const Vec2 lower_offset{0.0, 66.0};

    draw_flat_triangle(
        target,
        origin + left_offset + local_a,
        origin + left_offset + local_b,
        origin + left_offset + local_c,
        make_pixel(255, 95, 85),
        0.55);

    draw_flat_triangle(
        target,
        origin + right_offset + (local_a * 0.65),
        origin + right_offset + (local_b * 0.65),
        origin + right_offset + (local_c * 0.65),
        make_pixel(90, 205, 255),
        0.45);

    draw_triangle_gradient(
        target,
        make_screen_vertex(origin + lower_offset + (local_a * 1.25), make_pixel(255, 225, 80), 0.35),
        make_screen_vertex(origin + lower_offset + (local_b * 1.25), make_pixel(120, 245, 150), 0.35),
        make_screen_vertex(origin + lower_offset + (local_c * 1.25), make_pixel(150, 130, 255), 0.35));

    draw_circle(target.color, static_cast<int>(origin.x), static_cast<int>(origin.y), 3, make_pixel(255, 255, 255));
}

void draw_vec2_rotation_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 local_a{0.0, -34.0};
    const Vec2 local_b{-28.0, 26.0};
    const Vec2 local_c{30.0, 26.0};
    const Vec2 center{128.0, 128.0};

    draw_flat_triangle(
        target,
        center + rotate(local_a, 0.0),
        center + rotate(local_b, 0.0),
        center + rotate(local_c, 0.0),
        make_pixel(255, 95, 85),
        0.6);

    draw_flat_triangle(
        target,
        center + Vec2{-66.0, 0.0} + rotate(local_a, pi / 4.0),
        center + Vec2{-66.0, 0.0} + rotate(local_b, pi / 4.0),
        center + Vec2{-66.0, 0.0} + rotate(local_c, pi / 4.0),
        make_pixel(255, 215, 90),
        0.5);

    draw_flat_triangle(
        target,
        center + Vec2{66.0, 0.0} + rotate(local_a, -pi / 4.0),
        center + Vec2{66.0, 0.0} + rotate(local_b, -pi / 4.0),
        center + Vec2{66.0, 0.0} + rotate(local_c, -pi / 4.0),
        make_pixel(90, 210, 255),
        0.5);

    draw_triangle_gradient(
        target,
        make_screen_vertex(center + Vec2{0.0, 64.0} + rotate(local_a * 1.1, pi), make_pixel(255, 120, 220), 0.4),
        make_screen_vertex(center + Vec2{0.0, 64.0} + rotate(local_b * 1.1, pi), make_pixel(120, 245, 160), 0.4),
        make_screen_vertex(center + Vec2{0.0, 64.0} + rotate(local_c * 1.1, pi), make_pixel(130, 150, 255), 0.4));

    draw_circle(target.color, static_cast<int>(center.x), static_cast<int>(center.y), 3, make_pixel(255, 255, 255));
}

void draw_transform2d_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 local_a{0.0, -28.0};
    const Vec2 local_b{-24.0, 22.0};
    const Vec2 local_c{26.0, 22.0};

    const Transform2D transforms[]{
        Transform2D{Vec2{64.0, 72.0}, -pi / 6.0, 1.0},
        Transform2D{Vec2{188.0, 72.0}, pi / 5.0, 0.75},
        Transform2D{Vec2{72.0, 184.0}, pi / 2.0, 1.15},
        Transform2D{Vec2{184.0, 184.0}, pi, 1.35},
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
        make_pixel(150, 120, 255),
    };

    for (int index = 0; index < 4; ++index)
    {
        draw_flat_triangle(
            target,
            transform_point(transforms[index], local_a),
            transform_point(transforms[index], local_b),
            transform_point(transforms[index], local_c),
            colors[index],
            0.5);

        draw_circle(
            target.color,
            static_cast<int>(std::round(transforms[index].position.x)),
            static_cast<int>(std::round(transforms[index].position.y)),
            2,
            make_pixel(255, 255, 255));
    }
}

void draw_vec3_projection_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    const Vec2 screen_center{128.0, 128.0};
    constexpr double focal_length = 96.0;

    const Vec3 near_a{-0.55, 0.45, 1.0};
    const Vec3 near_b{-0.95, -0.45, 1.0};
    const Vec3 near_c{-0.15, -0.45, 1.0};

    const Vec3 far_a{0.55, 0.45, 2.2};
    const Vec3 far_b{0.15, -0.45, 2.2};
    const Vec3 far_c{0.95, -0.45, 2.2};

    draw_flat_triangle(
        target,
        project_point(near_a, focal_length, screen_center),
        project_point(near_b, focal_length, screen_center),
        project_point(near_c, focal_length, screen_center),
        make_pixel(255, 95, 85),
        0.45);

    draw_flat_triangle(
        target,
        project_point(far_a, focal_length, screen_center),
        project_point(far_b, focal_length, screen_center),
        project_point(far_c, focal_length, screen_center),
        make_pixel(90, 205, 255),
        0.65);
}

void draw_transform3d_projection_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    const Vec2 screen_center{128.0, 128.0};
    constexpr double focal_length = 96.0;

    const Vec3 local_a{0.0, 0.5, 0.0};
    const Vec3 local_b{-0.45, -0.4, 0.0};
    const Vec3 local_c{0.45, -0.4, 0.0};

    const Transform3D transforms[]{
        Transform3D{Vec3{-0.85, 0.35, 1.2}, 0.75, 0.0},
        Transform3D{Vec3{0.85, 0.35, 2.2}, 0.75, 0.0},
        Transform3D{Vec3{0.0, -0.55, 1.55}, 1.1, 0.0},
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        const Vec3 world_a = transform_point(transforms[index], local_a);
        const Vec3 world_b = transform_point(transforms[index], local_b);
        const Vec3 world_c = transform_point(transforms[index], local_c);

        draw_flat_triangle(
            target,
            project_point(world_a, focal_length, screen_center),
            project_point(world_b, focal_length, screen_center),
            project_point(world_c, focal_length, screen_center),
            colors[index],
            world_a.z);

        const Vec2 projected_origin = project_point(transforms[index].position, focal_length, screen_center);
        draw_circle(
            target.color,
            static_cast<int>(std::round(projected_origin.x)),
            static_cast<int>(std::round(projected_origin.y)),
            2,
            make_pixel(255, 255, 255));
    }
}

void draw_transform3d_rotation_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;
    constexpr double focal_length = 110.0;

    const Vec2 screen_center{128.0, 128.0};
    const Vec3 local_a{0.0, 0.48, 0.0};
    const Vec3 local_b{-0.55, -0.42, 0.0};
    const Vec3 local_c{0.55, -0.42, 0.0};

    const Transform3D transforms[]{
        Transform3D{Vec3{-0.9, 0.25, 2.0}, 0.85, -pi / 4.0},
        Transform3D{Vec3{0.0, 0.25, 2.0}, 0.85, 0.0},
        Transform3D{Vec3{0.9, 0.25, 2.0}, 0.85, pi / 4.0},
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(255, 215, 90),
        make_pixel(90, 205, 255),
    };

    for (int index = 0; index < 3; ++index)
    {
        const Vec3 world_a = transform_point(transforms[index], local_a);
        const Vec3 world_b = transform_point(transforms[index], local_b);
        const Vec3 world_c = transform_point(transforms[index], local_c);

        draw_triangle_gradient(
            target,
            make_screen_vertex(project_point(world_a, focal_length, screen_center), colors[index], world_a.z),
            make_screen_vertex(project_point(world_b, focal_length, screen_center), colors[index], world_b.z),
            make_screen_vertex(project_point(world_c, focal_length, screen_center), colors[index], world_c.z));

        const Vec2 projected_origin = project_point(transforms[index].position, focal_length, screen_center);
        draw_circle(
            target.color,
            static_cast<int>(std::round(projected_origin.x)),
            static_cast<int>(std::round(projected_origin.y)),
            2,
            make_pixel(255, 255, 255));
    }
}

void draw_matrix_transform_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;
    constexpr double focal_length = 112.0;

    const Vec2 screen_center{128.0, 128.0};
    const Vec3 local_a{0.0, 0.48, 0.0};
    const Vec3 local_b{-0.52, -0.40, 0.0};
    const Vec3 local_c{0.52, -0.40, 0.0};

    const Mat4 transforms[]{
        matrix_from_transform(Transform3D{Vec3{-0.85, 0.35, 1.8}, 0.85, -pi / 5.0}),
        matrix_from_transform(Transform3D{Vec3{0.85, 0.35, 1.8}, 0.85, pi / 5.0}),
        matrix_from_transform(Transform3D{Vec3{0.0, -0.55, 2.4}, 1.35, 0.0}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        const Vec3 world_a = transform_point(transforms[index], local_a);
        const Vec3 world_b = transform_point(transforms[index], local_b);
        const Vec3 world_c = transform_point(transforms[index], local_c);

        draw_triangle_gradient(
            target,
            make_screen_vertex(project_point(world_a, focal_length, screen_center), colors[index], world_a.z),
            make_screen_vertex(project_point(world_b, focal_length, screen_center), colors[index], world_b.z),
            make_screen_vertex(project_point(world_c, focal_length, screen_center), colors[index], world_c.z));
    }
}

void draw_model_transform_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;
    constexpr double focal_length = 112.0;

    const Vec2 screen_center{128.0, 128.0};
    const TriangleMesh3D mesh{
        Vec3{0.0, 0.50, 0.0},
        Vec3{-0.48, -0.38, 0.0},
        Vec3{0.48, -0.38, 0.0},
        make_pixel(255, 255, 255),
    };

    const Mat4 model_matrices[]{
        matrix_from_transform(Transform3D{Vec3{-0.90, 0.35, 1.7}, 0.85, -pi / 5.0}),
        matrix_from_transform(Transform3D{Vec3{0.85, 0.20, 2.2}, 1.15, pi / 6.0}),
        matrix_from_transform(Transform3D{Vec3{0.00, -0.55, 1.45}, 0.65, 0.0}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        TriangleMesh3D instance_mesh = mesh;
        instance_mesh.color = colors[index];
        draw_mesh_triangle(target, instance_mesh, model_matrices[index], focal_length, screen_center);
    }
}

void draw_parent_child_transform_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;
    constexpr double focal_length = 112.0;

    const Vec2 screen_center{128.0, 128.0};
    const TriangleMesh3D mesh{
        Vec3{0.0, 0.42, 0.0},
        Vec3{-0.36, -0.30, 0.0},
        Vec3{0.36, -0.30, 0.0},
        make_pixel(255, 255, 255),
    };

    const Mat4 parent_matrix = matrix_from_transform(Transform3D{Vec3{0.0, 0.0, 1.9}, 1.0, pi / 5.0});

    const Mat4 child_local_matrices[]{
        matrix_from_transform(Transform3D{Vec3{-0.75, 0.25, 0.0}, 0.75, -pi / 6.0}),
        matrix_from_transform(Transform3D{Vec3{0.75, 0.25, 0.0}, 0.75, pi / 6.0}),
        matrix_from_transform(Transform3D{Vec3{0.0, -0.55, 0.0}, 0.9, pi}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        TriangleMesh3D instance_mesh = mesh;
        instance_mesh.color = colors[index];

        const Mat4 child_world_matrix = multiply(parent_matrix, child_local_matrices[index]);
        draw_mesh_triangle(target, instance_mesh, child_world_matrix, focal_length, screen_center);
    }
}

void draw_camera_position_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.35, 0.0, -0.25}, 112.0};
    const TriangleMesh3D mesh{
        Vec3{0.0, 0.45, 0.0},
        Vec3{-0.38, -0.32, 0.0},
        Vec3{0.38, -0.32, 0.0},
        make_pixel(255, 255, 255),
    };

    const Mat4 model_matrices[]{
        matrix_from_transform(Transform3D{Vec3{-0.85, 0.30, 1.55}, 0.9, -pi / 8.0}),
        matrix_from_transform(Transform3D{Vec3{0.60, 0.20, 2.05}, 1.2, pi / 7.0}),
        matrix_from_transform(Transform3D{Vec3{-0.10, -0.55, 1.35}, 0.75, 0.0}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        TriangleMesh3D instance_mesh = mesh;
        instance_mesh.color = colors[index];
        draw_mesh_triangle(target, instance_mesh, model_matrices[index], camera, screen_center);
    }
}

void draw_camera_yaw_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.20}, 112.0, pi / 10.0};
    const TriangleMesh3D mesh{
        Vec3{0.0, 0.45, 0.0},
        Vec3{-0.36, -0.30, 0.0},
        Vec3{0.36, -0.30, 0.0},
        make_pixel(255, 255, 255),
    };

    const Mat4 model_matrices[]{
        matrix_from_transform(Transform3D{Vec3{-0.85, 0.25, 1.65}, 0.9, -pi / 8.0}),
        matrix_from_transform(Transform3D{Vec3{0.55, 0.25, 2.05}, 1.15, pi / 7.0}),
        matrix_from_transform(Transform3D{Vec3{-0.10, -0.55, 1.45}, 0.75, 0.0}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        TriangleMesh3D instance_mesh = mesh;
        instance_mesh.color = colors[index];
        draw_mesh_triangle(target, instance_mesh, model_matrices[index], camera, screen_center);
    }
}

void draw_near_plane_rejection_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, 0.0}, 112.0, 0.0, 0.25};
    const TriangleMesh3D mesh{
        Vec3{0.0, 0.45, 0.0},
        Vec3{-0.36, -0.30, 0.0},
        Vec3{0.36, -0.30, 0.0},
        make_pixel(255, 255, 255),
    };

    const Mat4 model_matrices[]{
        matrix_from_transform(Transform3D{Vec3{-0.75, 0.20, 1.40}, 0.9, -pi / 8.0}),
        matrix_from_transform(Transform3D{Vec3{0.75, 0.20, 0.16}, 0.9, pi / 8.0}),
        matrix_from_transform(Transform3D{Vec3{0.0, -0.60, 0.55}, 0.7, 0.0}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(90, 205, 255),
        make_pixel(255, 215, 90),
    };

    for (int index = 0; index < 3; ++index)
    {
        TriangleMesh3D instance_mesh = mesh;
        instance_mesh.color = colors[index];
        draw_mesh_triangle(target, instance_mesh, model_matrices[index], camera, screen_center);
    }
}

void draw_indexed_mesh_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1};
    const Mesh3D quad_mesh{
        std::vector<Vec3>{
            Vec3{-0.55, 0.45, 0.0},
            Vec3{0.55, 0.45, 0.0},
            Vec3{0.55, -0.45, 0.0},
            Vec3{-0.55, -0.45, 0.0},
        },
        std::vector<int>{
            0, 3, 1,
            1, 3, 2,
        },
        make_pixel(255, 215, 90),
    };

    const Mat4 transforms[]{
        matrix_from_transform(Transform3D{Vec3{-0.75, 0.20, 1.55}, 0.75, -pi / 8.0}),
        matrix_from_transform(Transform3D{Vec3{0.70, 0.05, 2.05}, 1.05, pi / 7.0}),
    };

    draw_indexed_mesh(target, quad_mesh, transforms[0], camera, screen_center);

    Mesh3D blue_mesh = quad_mesh;
    blue_mesh.color = make_pixel(90, 205, 255);
    draw_indexed_mesh(target, blue_mesh, transforms[1], camera, screen_center);
}

void draw_multiple_meshes_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1};

    const Mesh3D triangle_mesh{
        std::vector<Vec3>{
            Vec3{0.0, 0.50, 0.0},
            Vec3{-0.48, -0.38, 0.0},
            Vec3{0.48, -0.38, 0.0},
        },
        std::vector<int>{0, 1, 2},
        make_pixel(255, 95, 85),
    };

    const Mesh3D quad_mesh{
        std::vector<Vec3>{
            Vec3{-0.45, 0.35, 0.0},
            Vec3{0.45, 0.35, 0.0},
            Vec3{0.45, -0.35, 0.0},
            Vec3{-0.45, -0.35, 0.0},
        },
        std::vector<int>{
            0, 3, 1,
            1, 3, 2,
        },
        make_pixel(90, 205, 255),
    };

    draw_indexed_mesh(
        target,
        triangle_mesh,
        matrix_from_transform(Transform3D{Vec3{-0.75, 0.20, 1.45}, 0.9, -pi / 10.0}),
        camera,
        screen_center);

    draw_indexed_mesh(
        target,
        quad_mesh,
        matrix_from_transform(Transform3D{Vec3{0.70, 0.05, 1.85}, 1.05, pi / 8.0}),
        camera,
        screen_center);

    Mesh3D yellow_triangle = triangle_mesh;
    yellow_triangle.color = make_pixel(255, 215, 90);
    draw_indexed_mesh(
        target,
        yellow_triangle,
        matrix_from_transform(Transform3D{Vec3{0.00, -0.65, 1.25}, 0.7, pi}),
        camera,
        screen_center);
}

void draw_flat_shading_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1};
    const Mesh3D triangle_mesh{
        std::vector<Vec3>{
            Vec3{0.0, 0.50, 0.0},
            Vec3{-0.48, -0.38, 0.0},
            Vec3{0.48, -0.38, 0.0},
        },
        std::vector<int>{0, 1, 2},
        make_pixel(255, 160, 90),
    };

    const Vec3 light_direction = normalize(Vec3{-0.35, 0.40, 1.0});

    draw_indexed_mesh_flat_lit(
        target,
        triangle_mesh,
        matrix_from_transform(Transform3D{Vec3{-0.78, 0.20, 1.60}, 0.9, -pi / 3.0}),
        camera,
        screen_center,
        light_direction);

    draw_indexed_mesh_flat_lit(
        target,
        triangle_mesh,
        matrix_from_transform(Transform3D{Vec3{0.0, 0.10, 1.70}, 0.9, 0.0}),
        camera,
        screen_center,
        light_direction);

    draw_indexed_mesh_flat_lit(
        target,
        triangle_mesh,
        matrix_from_transform(Transform3D{Vec3{0.78, 0.20, 1.60}, 0.9, pi / 3.0}),
        camera,
        screen_center,
        light_direction);
}

void draw_vertex_lighting_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1};
    const Vec3 light_direction = normalize(Vec3{-0.30, 0.45, 1.0});

    const LitMesh3D lit_triangle{
        std::vector<Vec3>{
            Vec3{0.0, 0.58, 0.0},
            Vec3{-0.58, -0.42, 0.0},
            Vec3{0.58, -0.42, 0.0},
        },
        std::vector<Vec3>{
            normalize(Vec3{0.0, 0.55, 1.0}),
            normalize(Vec3{-0.75, -0.15, 1.0}),
            normalize(Vec3{0.75, -0.15, 1.0}),
        },
        std::vector<int>{0, 1, 2},
        make_pixel(255, 160, 90),
    };

    draw_indexed_mesh_vertex_lit(
        target,
        lit_triangle,
        matrix_from_transform(Transform3D{Vec3{-0.62, 0.15, 1.60}, 0.95, -pi / 10.0}),
        camera,
        screen_center,
        light_direction);

    draw_indexed_mesh_vertex_lit(
        target,
        lit_triangle,
        matrix_from_transform(Transform3D{Vec3{0.62, 0.15, 1.60}, 0.95, pi / 10.0}),
        camera,
        screen_center,
        light_direction);
}

void draw_textured_triangle_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1};
    const Texture texture = make_checker_texture();

    const TexturedTriangleMesh3D textured_triangle{
        Vec2Vertex{Vec3{0.0, 0.58, 0.0}, Vec2{0.5, 0.0}},
        Vec2Vertex{Vec3{-0.62, -0.42, 0.0}, Vec2{0.0, 1.0}},
        Vec2Vertex{Vec3{0.62, -0.42, 0.0}, Vec2{1.0, 1.0}},
    };

    draw_textured_triangle(
        target,
        textured_triangle,
        matrix_from_transform(Transform3D{Vec3{-0.62, 0.10, 1.55}, 0.95, -pi / 12.0}),
        camera,
        screen_center,
        texture);

    draw_textured_triangle(
        target,
        textured_triangle,
        matrix_from_transform(Transform3D{Vec3{0.62, 0.10, 1.85}, 1.10, pi / 10.0}),
        camera,
        screen_center,
        texture);
}

void draw_textured_quad_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const Vec2 screen_center{128.0, 128.0};
    const Camera camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1};
    const Texture texture = make_checker_texture();

    const TexturedMesh3D textured_quad{
        std::vector<Vec2Vertex>{
            Vec2Vertex{Vec3{-0.55, 0.42, 0.0}, Vec2{0.0, 0.0}},
            Vec2Vertex{Vec3{0.55, 0.42, 0.0}, Vec2{1.0, 0.0}},
            Vec2Vertex{Vec3{0.55, -0.42, 0.0}, Vec2{1.0, 1.0}},
            Vec2Vertex{Vec3{-0.55, -0.42, 0.0}, Vec2{0.0, 1.0}},
        },
        std::vector<int>{
            0, 3, 1,
            1, 3, 2,
        },
    };

    draw_textured_mesh(
        target,
        textured_quad,
        matrix_from_transform(Transform3D{Vec3{-0.62, 0.10, 1.55}, 0.95, -pi / 14.0}),
        camera,
        screen_center,
        texture);

    draw_textured_mesh(
        target,
        textured_quad,
        matrix_from_transform(Transform3D{Vec3{0.62, 0.05, 1.85}, 1.10, pi / 12.0}),
        camera,
        screen_center,
        texture);
}

void draw_render_context_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const RenderContext context{
        target,
        Camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1},
        Vec2{128.0, 128.0},
    };

    const Mesh3D triangle_mesh{
        std::vector<Vec3>{
            Vec3{0.0, 0.50, 0.0},
            Vec3{-0.48, -0.38, 0.0},
            Vec3{0.48, -0.38, 0.0},
        },
        std::vector<int>{0, 1, 2},
        make_pixel(255, 95, 85),
    };

    const TexturedMesh3D textured_quad{
        std::vector<Vec2Vertex>{
            Vec2Vertex{Vec3{-0.45, 0.35, 0.0}, Vec2{0.0, 0.0}},
            Vec2Vertex{Vec3{0.45, 0.35, 0.0}, Vec2{1.0, 0.0}},
            Vec2Vertex{Vec3{0.45, -0.35, 0.0}, Vec2{1.0, 1.0}},
            Vec2Vertex{Vec3{-0.45, -0.35, 0.0}, Vec2{0.0, 1.0}},
        },
        std::vector<int>{
            0, 3, 1,
            1, 3, 2,
        },
    };

    const Texture texture = make_checker_texture();

    draw_indexed_mesh(
        context,
        triangle_mesh,
        matrix_from_transform(Transform3D{Vec3{-0.70, 0.18, 1.55}, 0.85, -pi / 10.0}));

    draw_textured_mesh(
        context,
        textured_quad,
        matrix_from_transform(Transform3D{Vec3{0.62, 0.06, 1.80}, 1.05, pi / 12.0}),
        texture);
}

void draw_raster_stats_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_border(target.color, make_pixel(235, 235, 235));

    RasterStats wide_triangle_stats{};
    RasterStats thin_triangle_stats{};

    rasterize_triangle_pixels(
        target.width(),
        target.height(),
        Point{24, 210},
        Point{116, 42},
        Point{208, 210},
        [&](int x, int y, double weight_a, double weight_b, double weight_c)
        {
            const Pixel color = blend_pixels(
                make_pixel(255, 90, 85),
                make_pixel(255, 215, 90),
                make_pixel(90, 205, 255),
                weight_a,
                weight_b,
                weight_c);
            target.write_pixel_depth_tested(x, y, 0.45, color);
        },
        &wide_triangle_stats);

    rasterize_triangle_pixels(
        target.width(),
        target.height(),
        Point{26, 32},
        Point{230, 58},
        Point{34, 72},
        [&](int x, int y, double, double, double)
        {
            target.write_pixel_depth_tested(x, y, 0.25, make_pixel(120, 255, 180));
        },
        &thin_triangle_stats);

    std::cout << "Raster stats wide triangle: bbox pixels=" << wide_triangle_stats.bounding_box_pixels
              << ", covered pixels=" << wide_triangle_stats.covered_pixels << '\n';
    std::cout << "Raster stats thin triangle: bbox pixels=" << thin_triangle_stats.bounding_box_pixels
              << ", covered pixels=" << thin_triangle_stats.covered_pixels << '\n';
}

void draw_cached_matrices_image(Framebuffer& target)
{
    target.clear(make_pixel(9, 11, 16));

    draw_grid(target.color, 16, make_pixel(27, 31, 40));
    draw_line(target.color, 0, target.height() / 2, target.width() - 1, target.height() / 2, make_pixel(80, 92, 112));
    draw_line(target.color, target.width() / 2, 0, target.width() / 2, target.height() - 1, make_pixel(80, 92, 112));
    draw_border(target.color, make_pixel(235, 235, 235));

    constexpr double pi = 3.14159265358979323846;

    const RenderContext context{
        target,
        Camera{Vec3{0.0, 0.0, -0.25}, 112.0, 0.0, 0.1},
        Vec2{128.0, 128.0},
    };

    const Mesh3D triangle_mesh{
        std::vector<Vec3>{
            Vec3{0.0, 0.50, 0.0},
            Vec3{-0.48, -0.38, 0.0},
            Vec3{0.48, -0.38, 0.0},
        },
        std::vector<int>{0, 1, 2},
        make_pixel(255, 95, 85),
    };

    const Mat4 model_matrices[]{
        matrix_from_transform(Transform3D{Vec3{-0.78, 0.18, 1.50}, 0.70, -pi / 8.0}),
        matrix_from_transform(Transform3D{Vec3{0.00, 0.12, 1.65}, 0.90, 0.0}),
        matrix_from_transform(Transform3D{Vec3{0.78, 0.18, 1.85}, 1.10, pi / 8.0}),
    };

    const Pixel colors[]{
        make_pixel(255, 95, 85),
        make_pixel(255, 215, 90),
        make_pixel(90, 205, 255),
    };

    for (int index = 0; index < 3; ++index)
    {
        Mesh3D draw_mesh = triangle_mesh;
        draw_mesh.color = colors[index];
        draw_indexed_mesh(context, draw_mesh, model_matrices[index]);
    }
}

void draw_framebuffer_foundation_image(Image& target)
{
    
    target.clear(make_pixel(18, 20, 24));

    draw_color_bars(target, 8, 8, 240, 40);
    draw_gradient_rectangle(target, 8, 56, 112, 144);
    draw_checkerboard(
        target,
        136,
        56,
        112,
        144,
        16,
        make_pixel(230, 230, 230),
        make_pixel(42, 48, 58));
    draw_channel_test(target, 8, 208, 240, 36);
    draw_border(target, make_pixel(255, 255, 255));
}

void run_rendering_demo()
{
    constexpr int image_width = 256;
    constexpr int image_height = 256;

    Framebuffer diagnostic(image_width, image_height);
    diagnostic.clear(make_pixel(0, 0, 0));

    fill_gradient(diagnostic.color);
    draw_rectangle(diagnostic.color, 0, 0, 64*2, 64, make_pixel(255, 255, 255));
    draw_rectangle(diagnostic.color, 32, 32, 48, 32, make_pixel(255, 80, 80));
    draw_rectangle(diagnostic.color, 176, 48, 40, 96, make_pixel(60, 160, 255));
    draw_rectangle(diagnostic.color, 40, 180, 176, 24, make_pixel(20, 20, 20));
    draw_circle(diagnostic.color, 128, 128, 40, make_pixel(80, 255, 120));
    draw_circle(diagnostic.color, 72, 168, 24, make_pixel(255, 180, 40));
    draw_triangle_gradient(
        diagnostic,
        ScreenVertex{Point{170, 222}, make_pixel(0, 22, 255), 0.2},
        ScreenVertex{Point{160, 72}, make_pixel(0, 55, 200), 0.2},
        ScreenVertex{Point{232, 222}, make_pixel(0, 160, 255), 0.2});
    draw_triangle_gradient(
        diagnostic,
        ScreenVertex{Point{24, 222}, make_pixel(255, 60, 60), 0.8},
        ScreenVertex{Point{118, 46}, make_pixel(60, 255, 90), 0.8},
        ScreenVertex{Point{214, 222}, make_pixel(80, 120, 255), 0.8});
    draw_line(diagnostic.color, 0, 0, 255, 255, make_pixel(255, 255, 0));
    draw_line(diagnostic.color, 255, 0, 0, 255, make_pixel(0, 255, 255));
    draw_line(diagnostic.color, 20, 220, 235, 24, make_pixel(255, 0, 180));
    draw_line(diagnostic.color, 0, image_height / 2, image_width - 1, image_height / 2, make_pixel(255, 255, 255));
    draw_line(diagnostic.color, image_width / 2, 0, image_width / 2, image_height - 1, make_pixel(255, 255, 255));
    draw_border(diagnostic.color, make_pixel(255, 255, 255)); 

    constexpr const char* diagnostic_file_name = "cpu_renderer_00_diagnostic.ppm";
    constexpr const char* diagnostic_bmp_file_name = "cpu_renderer_00_diagnostic.bmp";

    if (!write_image_outputs(diagnostic_file_name, diagnostic_bmp_file_name, diagnostic.color))
    {
        return;
    } 

    
    Image framebuffer_foundation(image_width, image_height);
    draw_framebuffer_foundation_image(framebuffer_foundation);

    constexpr const char* foundation_file_name = "cpu_renderer_01_framebuffer.ppm";
    constexpr const char* foundation_bmp_file_name = "cpu_renderer_01_framebuffer.bmp";

    if (!write_image_outputs(foundation_file_name, foundation_bmp_file_name, framebuffer_foundation))
    {
        return;
    }
   
    Image primitive_diagnostics(image_width, image_height);
    draw_primitive_diagnostics_image(primitive_diagnostics);

    constexpr const char* primitive_file_name = "cpu_renderer_02_primitives.ppm";
    constexpr const char* primitive_bmp_file_name = "cpu_renderer_02_primitives.bmp";

    if (!write_image_outputs(primitive_file_name, primitive_bmp_file_name, primitive_diagnostics))
    {
        return;
    }
     
    Framebuffer triangle_baseline(image_width, image_height);
    draw_triangle_baseline_image(triangle_baseline);

    constexpr const char* triangle_file_name = "cpu_renderer_03_triangles.ppm";
    constexpr const char* triangle_bmp_file_name = "cpu_renderer_03_triangles.bmp";

    if (!write_image_outputs(triangle_file_name, triangle_bmp_file_name, triangle_baseline.color))
    {
        return;
    }

    Framebuffer rasterization_rules(image_width, image_height);
    draw_rasterization_rules_image(rasterization_rules);

    constexpr const char* raster_rules_file_name = "cpu_renderer_04_raster_rules.ppm";
    constexpr const char* raster_rules_bmp_file_name = "cpu_renderer_04_raster_rules.bmp";

    if (!write_image_outputs(raster_rules_file_name, raster_rules_bmp_file_name, rasterization_rules.color))
    {
        return;
    }

    Framebuffer clipping_rejection(image_width, image_height);
    draw_clipping_rejection_image(clipping_rejection);

    constexpr const char* clipping_file_name = "cpu_renderer_05_clipping.ppm";
    constexpr const char* clipping_bmp_file_name = "cpu_renderer_05_clipping.bmp";

    if (!write_image_outputs(clipping_file_name, clipping_bmp_file_name, clipping_rejection.color))
    {
        return;
    }

    Framebuffer triangle_pipeline(image_width, image_height);
    draw_triangle_pipeline_image(triangle_pipeline);

    constexpr const char* pipeline_file_name = "cpu_renderer_06_triangle_pipeline.ppm";
    constexpr const char* pipeline_bmp_file_name = "cpu_renderer_06_triangle_pipeline.bmp";

    if (!write_image_outputs(pipeline_file_name, pipeline_bmp_file_name, triangle_pipeline.color))
    {
        return;
    }

    Framebuffer depth_buffering(image_width, image_height);
    draw_depth_buffering_image(depth_buffering);

    constexpr const char* depth_file_name = "cpu_renderer_07_depth.ppm";
    constexpr const char* depth_bmp_file_name = "cpu_renderer_07_depth.bmp";

    if (!write_image_outputs(depth_file_name, depth_bmp_file_name, depth_buffering.color))
    {
        return;
    }

    const Image depth_debug = make_depth_debug_image(depth_buffering);

    constexpr const char* depth_debug_file_name = "cpu_renderer_08_depth_debug.ppm";
    constexpr const char* depth_debug_bmp_file_name = "cpu_renderer_08_depth_debug.bmp";

    if (!write_image_outputs(depth_debug_file_name, depth_debug_bmp_file_name, depth_debug))
    {
        return;
    }

    Framebuffer depth_compare_rules(image_width, image_height);
    draw_depth_compare_rules_image(depth_compare_rules);

    constexpr const char* depth_compare_file_name = "cpu_renderer_09_depth_compare.ppm";
    constexpr const char* depth_compare_bmp_file_name = "cpu_renderer_09_depth_compare.bmp";

    if (!write_image_outputs(depth_compare_file_name, depth_compare_bmp_file_name, depth_compare_rules.color))
    {
        return;
    }

    Framebuffer depth_range(image_width, image_height);
    draw_depth_range_image(depth_range);

    constexpr const char* depth_range_file_name = "cpu_renderer_10_depth_range.ppm";
    constexpr const char* depth_range_bmp_file_name = "cpu_renderer_10_depth_range.bmp";

    if (!write_image_outputs(depth_range_file_name, depth_range_bmp_file_name, depth_range.color))
    {
        return;
    }

    const Image depth_range_debug = make_depth_debug_image(depth_range);

    constexpr const char* depth_range_debug_file_name = "cpu_renderer_11_depth_range_debug.ppm";
    constexpr const char* depth_range_debug_bmp_file_name = "cpu_renderer_11_depth_range_debug.bmp";

    if (!write_image_outputs(depth_range_debug_file_name, depth_range_debug_bmp_file_name, depth_range_debug))
    {
        return;
    }

    Framebuffer vec2_transform(image_width, image_height);
    draw_vec2_transform_image(vec2_transform);

    constexpr const char* vec2_transform_file_name = "cpu_renderer_12_vec2_transform.ppm";
    constexpr const char* vec2_transform_bmp_file_name = "cpu_renderer_12_vec2_transform.bmp";

    if (!write_image_outputs(vec2_transform_file_name, vec2_transform_bmp_file_name, vec2_transform.color))
    {
        return;
    }

    Framebuffer vec2_rotation(image_width, image_height);
    draw_vec2_rotation_image(vec2_rotation);

    constexpr const char* vec2_rotation_file_name = "cpu_renderer_13_vec2_rotation.ppm";
    constexpr const char* vec2_rotation_bmp_file_name = "cpu_renderer_13_vec2_rotation.bmp";

    if (!write_image_outputs(vec2_rotation_file_name, vec2_rotation_bmp_file_name, vec2_rotation.color))
    {
        return;
    }

    Framebuffer transform2d(image_width, image_height);
    draw_transform2d_image(transform2d);

    constexpr const char* transform2d_file_name = "cpu_renderer_14_transform2d.ppm";
    constexpr const char* transform2d_bmp_file_name = "cpu_renderer_14_transform2d.bmp";

    if (!write_image_outputs(transform2d_file_name, transform2d_bmp_file_name, transform2d.color))
    {
        return;
    }

    Framebuffer vec3_projection(image_width, image_height);
    draw_vec3_projection_image(vec3_projection);

    constexpr const char* vec3_projection_file_name = "cpu_renderer_15_vec3_projection.ppm";
    constexpr const char* vec3_projection_bmp_file_name = "cpu_renderer_15_vec3_projection.bmp";

    if (!write_image_outputs(vec3_projection_file_name, vec3_projection_bmp_file_name, vec3_projection.color))
    {
        return;
    }

    Framebuffer transform3d_projection(image_width, image_height);
    draw_transform3d_projection_image(transform3d_projection);

    constexpr const char* transform3d_projection_file_name = "cpu_renderer_16_transform3d_projection.ppm";
    constexpr const char* transform3d_projection_bmp_file_name = "cpu_renderer_16_transform3d_projection.bmp";

    if (!write_image_outputs(
            transform3d_projection_file_name,
            transform3d_projection_bmp_file_name,
            transform3d_projection.color))
    {
        return;
    }

    Framebuffer transform3d_rotation(image_width, image_height);
    draw_transform3d_rotation_image(transform3d_rotation);

    constexpr const char* transform3d_rotation_file_name = "cpu_renderer_17_transform3d_rotation.ppm";
    constexpr const char* transform3d_rotation_bmp_file_name = "cpu_renderer_17_transform3d_rotation.bmp";

    if (!write_image_outputs(
            transform3d_rotation_file_name,
            transform3d_rotation_bmp_file_name,
            transform3d_rotation.color))
    {
        return;
    }

    Framebuffer matrix_transform(image_width, image_height);
    draw_matrix_transform_image(matrix_transform);

    constexpr const char* matrix_transform_file_name = "cpu_renderer_18_matrix_transform.ppm";
    constexpr const char* matrix_transform_bmp_file_name = "cpu_renderer_18_matrix_transform.bmp";

    if (!write_image_outputs(matrix_transform_file_name, matrix_transform_bmp_file_name, matrix_transform.color))
    {
        return;
    }

    Framebuffer model_transform(image_width, image_height);
    draw_model_transform_image(model_transform);

    constexpr const char* model_transform_file_name = "cpu_renderer_19_model_transform.ppm";
    constexpr const char* model_transform_bmp_file_name = "cpu_renderer_19_model_transform.bmp";

    if (!write_image_outputs(model_transform_file_name, model_transform_bmp_file_name, model_transform.color))
    {
        return;
    }

    Framebuffer parent_child_transform(image_width, image_height);
    draw_parent_child_transform_image(parent_child_transform);

    constexpr const char* parent_child_file_name = "cpu_renderer_20_parent_child_transform.ppm";
    constexpr const char* parent_child_bmp_file_name = "cpu_renderer_20_parent_child_transform.bmp";

    if (!write_image_outputs(parent_child_file_name, parent_child_bmp_file_name, parent_child_transform.color))
    {
        return;
    }

    Framebuffer camera_position(image_width, image_height);
    draw_camera_position_image(camera_position);

    constexpr const char* camera_position_file_name = "cpu_renderer_21_camera_position.ppm";
    constexpr const char* camera_position_bmp_file_name = "cpu_renderer_21_camera_position.bmp";

    if (!write_image_outputs(camera_position_file_name, camera_position_bmp_file_name, camera_position.color))
    {
        return;
    }

    Framebuffer camera_yaw(image_width, image_height);
    draw_camera_yaw_image(camera_yaw);

    constexpr const char* camera_yaw_file_name = "cpu_renderer_22_camera_yaw.ppm";
    constexpr const char* camera_yaw_bmp_file_name = "cpu_renderer_22_camera_yaw.bmp";

    if (!write_image_outputs(camera_yaw_file_name, camera_yaw_bmp_file_name, camera_yaw.color))
    {
        return;
    }

    Framebuffer near_plane_rejection(image_width, image_height);
    draw_near_plane_rejection_image(near_plane_rejection);

    constexpr const char* near_plane_file_name = "cpu_renderer_23_near_plane.ppm";
    constexpr const char* near_plane_bmp_file_name = "cpu_renderer_23_near_plane.bmp";

    if (!write_image_outputs(near_plane_file_name, near_plane_bmp_file_name, near_plane_rejection.color))
    {
        return;
    }

    Framebuffer indexed_mesh(image_width, image_height);
    draw_indexed_mesh_image(indexed_mesh);

    constexpr const char* indexed_mesh_file_name = "cpu_renderer_24_indexed_mesh.ppm";
    constexpr const char* indexed_mesh_bmp_file_name = "cpu_renderer_24_indexed_mesh.bmp";

    if (!write_image_outputs(indexed_mesh_file_name, indexed_mesh_bmp_file_name, indexed_mesh.color))
    {
        return;
    }

    Framebuffer multiple_meshes(image_width, image_height);
    draw_multiple_meshes_image(multiple_meshes);

    constexpr const char* multiple_meshes_file_name = "cpu_renderer_25_multiple_meshes.ppm";
    constexpr const char* multiple_meshes_bmp_file_name = "cpu_renderer_25_multiple_meshes.bmp";

    if (!write_image_outputs(multiple_meshes_file_name, multiple_meshes_bmp_file_name, multiple_meshes.color))
    {
        return;
    }

    Framebuffer flat_shading(image_width, image_height);
    draw_flat_shading_image(flat_shading);

    constexpr const char* flat_shading_file_name = "cpu_renderer_26_flat_shading.ppm";
    constexpr const char* flat_shading_bmp_file_name = "cpu_renderer_26_flat_shading.bmp";

    if (!write_image_outputs(flat_shading_file_name, flat_shading_bmp_file_name, flat_shading.color))
    {
        return;
    }

    Framebuffer vertex_lighting(image_width, image_height);
    draw_vertex_lighting_image(vertex_lighting);

    constexpr const char* vertex_lighting_file_name = "cpu_renderer_27_vertex_lighting.ppm";
    constexpr const char* vertex_lighting_bmp_file_name = "cpu_renderer_27_vertex_lighting.bmp";

    if (!write_image_outputs(vertex_lighting_file_name, vertex_lighting_bmp_file_name, vertex_lighting.color))
    {
        return;
    }

    Framebuffer textured_triangle(image_width, image_height);
    draw_textured_triangle_image(textured_triangle);

    constexpr const char* textured_triangle_file_name = "cpu_renderer_28_textured_triangle.ppm";
    constexpr const char* textured_triangle_bmp_file_name = "cpu_renderer_28_textured_triangle.bmp";

    if (!write_image_outputs(textured_triangle_file_name, textured_triangle_bmp_file_name, textured_triangle.color))
    {
        return;
    }

    Framebuffer textured_quad(image_width, image_height);
    draw_textured_quad_image(textured_quad);

    constexpr const char* textured_quad_file_name = "cpu_renderer_29_textured_quad.ppm";
    constexpr const char* textured_quad_bmp_file_name = "cpu_renderer_29_textured_quad.bmp";

    if (!write_image_outputs(textured_quad_file_name, textured_quad_bmp_file_name, textured_quad.color))
    {
        return;
    }

    Framebuffer render_context(image_width, image_height);
    draw_render_context_image(render_context);

    constexpr const char* render_context_file_name = "cpu_renderer_30_render_context.ppm";
    constexpr const char* render_context_bmp_file_name = "cpu_renderer_30_render_context.bmp";

    if (!write_image_outputs(render_context_file_name, render_context_bmp_file_name, render_context.color))
    {
        return;
    }

    Framebuffer raster_stats(image_width, image_height);
    draw_raster_stats_image(raster_stats);

    constexpr const char* raster_stats_file_name = "cpu_renderer_31_raster_stats.ppm";
    constexpr const char* raster_stats_bmp_file_name = "cpu_renderer_31_raster_stats.bmp";

    if (!write_image_outputs(raster_stats_file_name, raster_stats_bmp_file_name, raster_stats.color))
    {
        return;
    }

    Framebuffer cached_matrices(image_width, image_height);
    draw_cached_matrices_image(cached_matrices);

    constexpr const char* cached_matrices_file_name = "cpu_renderer_32_cached_matrices.ppm";
    constexpr const char* cached_matrices_bmp_file_name = "cpu_renderer_32_cached_matrices.bmp";

    if (!write_image_outputs(cached_matrices_file_name, cached_matrices_bmp_file_name, cached_matrices.color))
    {
        return;
    }
}
