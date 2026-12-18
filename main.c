#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

constexpr int IMAGE_HEIGHT = 160;
constexpr int IMAGE_WIDTH = 120;
constexpr int FB_SIZE = IMAGE_HEIGHT * IMAGE_WIDTH * 3; // 3 bytes ppx

typedef struct {
    float x, y, z;
} Vec3;

static inline Vec3 vec(float x, float y, float z) {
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

int main(void) {
    // File Setup
    FILE* file = fopen("images/image.ppm", "wb");
    if (file == NULL) {
        perror("fopen failed");
        return 1;
    }
    fprintf(file, "P6\n255\n%d %d\n255\n", IMAGE_HEIGHT, IMAGE_WIDTH); // file header

    // Raytracer
    uint8_t *frame_buffer = malloc(FB_SIZE);

    for (int r = 0; r < IMAGE_HEIGHT; ++r) {
        for (int c = 0; c < IMAGE_WIDTH; ++c) {
            int idx = (r * IMAGE_WIDTH + c) * 3;

            frame_buffer[idx] = 255;     // red
            frame_buffer[idx + 1] = 255; // green
            frame_buffer[idx + 2] = 255; // blue
        }
    }

    // File Close
    fwrite(frame_buffer, 1, FB_SIZE, file); // write frame buffer
    free(frame_buffer);
    fclose(file);
    return 0;
}
