cmake_minimum_required(VERSION 3.16)
project(CubeFS LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(FUSE3 REQUIRED IMPORTED_TARGET fuse3)

add_executable(cubefs cubefs.c cube.c solver.c net.c)
target_link_libraries(cubefs PRIVATE PkgConfig::FUSE3)
target_compile_options(cubefs PRIVATE -Wall -Wextra -Wpedantic)
set_source_files_properties(cubefs.c PROPERTIES COMPILE_OPTIONS -Wno-unused-parameter)

