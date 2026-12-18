cmake_minimum_required(VERSION 3.25)
project(stupid_raytracer C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(stupid_raytracer main.c
        viewer/ppm_viewer.h)

target_compile_options(stupid_raytracer PRIVATE -Wall -Wextra -Wpedantic)