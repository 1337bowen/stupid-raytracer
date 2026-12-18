#include "ppm_viewer.h"

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

static uint8_t* load_ppm(const char *path) {
    // Parse header
    FILE* file = fopen(path, "rb");
    if (!file) {
        printf("error: fopen()");
        return nullptr;
    }

    int w, h, maxval;
    if (fscanf(file, "P6 %d %d %d", &w, &h, &maxval) != 3) {
        printf("error: header parsing");
        fclose(file);
        return nullptr;
    }
    fgetc(file); // consume 1 whitespace character following max value

    // Read from file
    size_t buf_size = w * h * 3;
    uint8_t* buf = malloc(buf_size);
    if (fread(buf, 1, buf_size, file) != buf_size) {
        printf("error: fread()");
        free(buf);
        fclose(file);
        return nullptr;
    }

    // Pass off pointer to uint8_t malloc
    fclose(file);
    return buf;
}

int display_ppm(const char* path) {
    uint8_t* fb = load_ppm(path);
    if (fb == nullptr) {
        printf("error: load_ppm()");
        return 1;
    }

    // SDL


    return 0;
}

