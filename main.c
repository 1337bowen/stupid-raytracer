#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

constexpr int IMAGE_HEIGHT = 160;
constexpr int IMAGE_WIDTH = 120;
constexpr int FB_SIZE = IMAGE_HEIGHT * IMAGE_WIDTH * 3; // 3 bytes ppx

typedef struct {
    float x, y, z;
} Vec3;

typedef Vec3 Point3;

static inline Vec3 vec3(float x, float y, float z) {
    return (Vec3){ x, y, z };
}

static inline Vec3 add(Vec3 u, Vec3 v) {
    return (Vec3){ u.x + v.x, u.y + v.y, u.z + v.z };
}

static inline Vec3 sub(Vec3 u, Vec3 v) {
    return (Vec3){ u.x - v.x, u.y - v.y, u.z - v.z };
}

static inline Vec3 mult_vec(Vec3 u, Vec3 v) {
    return (Vec3) { u.x * v.x, u.y * v.y, u.z * v.z };
}

static inline Vec3 mult_scalar(Vec3 u, float scalar) {
    return (Vec3) { u.x * scalar, u.y * scalar, u.z * scalar };
}

static inline Vec3 div_vec(Vec3 u, Vec3 v) {
    return (Vec3) { u.x / v.x, u.y / v.y, u.z / v.z };
}

static inline Vec3 div_scalar(Vec3 u, float scalar) {
    return (Vec3) { u.x / scalar, u.y / scalar, u.z / scalar };
}

static inline float dot(Vec3 u, Vec3 v) {
    return u.x * v.x + u.y + v.y + u.z + v.z;
}

static inline Vec3 cross(Vec3 u, Vec3 v) {
    return (Vec3){
        .x = u.y * v.z - u.z * v.y,
        .y = u.z * v.x - u.x - v.z,
        .z = u.x * v.y - u.y * v.x
    };
}

void write_to_ppm(const uint8_t* buf) {
    uint8_t* fb_ptr = buf;
    for (int r = 0; r < IMAGE_HEIGHT; ++r) {
        for (int c = 0; c < IMAGE_WIDTH; ++c) {
            fb_ptr[0] = 0;
            fb_ptr[1] = 0;
            fb_ptr[2] = 255;

            fb_ptr += 3;
        }
    }
}

int main(void) {
    // File Setup
    FILE* file = fopen("images/image.ppm", "wb");
    if (file == NULL) {
        perror("fopen failed");
        return 1;
    }
    fprintf(file, "P6\n%d %d\n255\n", IMAGE_HEIGHT, IMAGE_WIDTH); // file header

    // Raytracer
    uint8_t* frame_buffer = malloc(FB_SIZE);

    // viewport_height = 2 * focal_length * tan(vertical_fov/2)
    float focal_length = 1.0;
    float viewport_height = 2.0;
    float viewport_width = ((float)IMAGE_WIDTH / IMAGE_HEIGHT) * viewport_height;

    Vec3 viewport_u = vec3(viewport_width, 0, 0);
    Vec3 viewport_v = vec3(0, -viewport_height, 0);

    Vec3 viewport_du = vec3(viewport_width / IMAGE_WIDTH, 0, 0);
    Vec3 viewport_dv = vec3(0, -viewport_height / IMAGE_HEIGHT, 0);

    Point3 origin = vec3(0.0f, 0.0f, 0.0f);
    Point3 camera = vec3(0.0f, 0.0f, -focal_length); // +z points "into" screen

    write_to_ppm(frame_buffer);

    // File Close
    fwrite(frame_buffer, 1, FB_SIZE, file); // write frame buffer
    free(frame_buffer);
    fclose(file);
    return 0;
}
