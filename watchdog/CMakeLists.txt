
cmake_minimum_required(VERSION 3.16)
project(watchdog C)
 
option(STATIC_BUILD "Link fully static (used by the Docker build)" OFF)
 
find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED libpq libcurl)
 
add_executable(watchdog src/watchdog.c)
target_compile_options(watchdog PRIVATE -Wall -Wextra)

target_include_directories(watchdog PRIVATE ${DEPS_INCLUDE_DIRS})
target_link_directories(watchdog PRIVATE ${DEPS_LIBRARY_DIRS})
target_link_libraries(watchdog PRIVATE ${DEPS_LIBRARIES})

 