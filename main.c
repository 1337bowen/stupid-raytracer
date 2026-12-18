#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

constexpr int IMAGE_WIDTH = 160;
constexpr int IMAGE_HEIGHT = 120;
constexpr int FB_SIZE = IMAGE_HEIGHT * IMAGE_WIDTH * 3; // 3 bytes ppx

typedef struct {
    float x, y, z;
} Vec3;

typedef Vec3 Point3;
typedef Vec3 Color3;

static inline Vec3 vec3(float x, float y, float z) {
    return (Vec3){ x, y, z };
}

static inline Vec3 vec3_add(Vec3 u, Vec3 v) {
    return (Vec3){ u.x + v.x, u.y + v.y, u.z + v.z };
}

static inline Vec3 vec3_sub(Vec3 u, Vec3 v) {
    return (Vec3){ u.x - v.x, u.y - v.y, u.z - v.z };
}

static inline Vec3 vec3_mult(Vec3 u, Vec3 v) {
    return (Vec3) { u.x * v.x, u.y * v.y, u.z * v.z };
}

static inline Vec3 vec3_mult_scalar(Vec3 u, float scalar) {
    return (Vec3) { u.x * scalar, u.y * scalar, u.z * scalar };
}

static inline Vec3 vec3_div(Vec3 u, Vec3 v) {
    return (Vec3) { u.x / v.x, u.y / v.y, u.z / v.z };
}

static inline Vec3 vec3_div_scalar(Vec3 u, float scalar) {
    return (Vec3) { u.x / scalar, u.y / scalar, u.z / scalar };
}

static inline float vec3_dot(Vec3 u, Vec3 v) {
    return u.x * v.x + u.y * v.y + u.z * v.z;
}

static inline Vec3 vec3_cross(Vec3 u, Vec3 v) {
    return (Vec3){
        .x = u.y * v.z - u.z * v.y,
        .y = u.z * v.x - u.x * v.z,
        .z = u.x * v.y - u.y * v.x
    };
}

static float length(Vec3 u) {
    return (float)sqrt(u.x * u.x + u.y * u.y + u.z * u.z);
}

static Vec3 normalize(Vec3 u) {
    return vec3_mult_scalar(u, 1.0f / length(u));
}

typedef struct {
    Point3 origin;
    Vec3 dir;
} Ray;

static Ray ray(Vec3 o, Vec3 d) {
    return (Ray){
        .origin = o,
        .dir = d
    };
}

static Vec3 at(Ray r, float t) {
    return vec3_add(r.origin, vec3_mult_scalar(r.dir, t));
}

static Color3 get_ray_color(Ray r) {
    Vec3 unit_direction = normalize(r.dir);
    float a = 0.5f * (unit_direction.y + 1.0f);
    Color3 white = vec3(1.0f, 1.0f, 1.0f);
    Color3 blue = vec3(0.5f, 0.7f, 1.0f);

    // (1-a)*white + a*blue;
    return vec3_add(
        vec3_mult_scalar(white, (1.0f - a)),
        vec3_mult_scalar(blue, a)
        );
}

int main(void) {
    // File Setup
    FILE* file = fopen("images/image.ppm", "wb");
    if (file == NULL) {
        perror("fopen failed");
        return 1;
    }
    fprintf(file, "P6\n%d %d\n255\n", IMAGE_WIDTH, IMAGE_HEIGHT); // file header

    // Raytracer
    uint8_t* frame_buffer = malloc(FB_SIZE);

    // viewport_height = 2 * focal_length * tan(vertical_fov/2)
    float focal_length = 1.0f;
    float viewport_height = 2.0f;
    float viewport_width = ((float)IMAGE_WIDTH / IMAGE_HEIGHT) * viewport_height;

    Vec3 viewport_u = vec3(viewport_width, 0.0f, 0.0f);
    Vec3 viewport_v = vec3(0.0f, -viewport_height, 0.0f);

    Vec3 viewport_du = vec3(viewport_width / IMAGE_WIDTH, 0.0f, 0.0f);
    Vec3 viewport_dv = vec3(0.0f, -viewport_height / IMAGE_HEIGHT, 0.0f);

    Point3 origin = vec3(0.0f, 0.0f, 0.0f);
    Point3 camera = vec3(viewport_width / 2.0f, -viewport_height / 2.0f, -focal_length); // +z points "into" screen

    Point3 pixel_origin = vec3(viewport_width / (2.0f * IMAGE_WIDTH), -viewport_height / (2.0f * IMAGE_HEIGHT), 0.0f);
    uint8_t* fb_ptr = frame_buffer;
    Point3 row_start = pixel_origin;

    // Main Loop
    for (int r = 0; r < IMAGE_HEIGHT; ++r) {
        Point3 current_pixel = row_start;
        for (int c = 0; c < IMAGE_WIDTH; ++c) {
            Vec3 cam_to_px = vec3_sub(current_pixel, camera);
            Ray current_ray = ray(camera, cam_to_px);
            Color3 ray_color = get_ray_color(current_ray);

            fb_ptr[0] = (int)(ray_color.x * 255.0f);
            fb_ptr[1] = (int)(ray_color.y * 255.0f);
            fb_ptr[2] = (int)(ray_color.z * 255.0f);
            fb_ptr += 3;

            current_pixel = vec3_add(current_pixel, viewport_du);
        }
        row_start = vec3_add(row_start, viewport_dv);
    }

    // File Write & Frees
    fwrite(frame_buffer, 1, FB_SIZE, file);
    free(frame_buffer);
    fclose(file);
    return 0;
}
