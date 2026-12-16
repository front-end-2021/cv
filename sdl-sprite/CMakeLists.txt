cmake_minimum_required(VERSION 3.24)
project(SpriteGridDemo LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

include(FetchContent)

# ---------------------------------------------------------------------------
# SDL3: tự tải và build tĩnh (static) -> chỉ ra 1 file .exe, không cần SDL3.dll
# Bật USE_SYSTEM_SDL3=ON nếu máy đã cài SDL3 (vcpkg, MSYS2...).
# ---------------------------------------------------------------------------
option(USE_SYSTEM_SDL3 "Dùng SDL3 đã cài sẵn thay vì tự tải" OFF)

if(USE_SYSTEM_SDL3)
    find_package(SDL3 3.4 REQUIRED CONFIG)
else()
    set(SDL_SHARED       OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC       ON  CACHE BOOL "" FORCE)
    set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
    set(SDL_EXAMPLES     OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG        release-3.4.22
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(SDL3)
endif()

# nlohmann/json: đọc sprites.json (header-only)
FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(json)

# ---------------------------------------------------------------------------
add_executable(SpriteGridDemo
    src/main.cpp
    src/SpriteSheet.cpp
    src/SpriteSheet.h
    src/Character.cpp
    src/Character.h
)

target_link_libraries(SpriteGridDemo PRIVATE SDL3::SDL3 nlohmann_json::nlohmann_json)

if(MSVC)
    target_compile_options(SpriteGridDemo PRIVATE /W4 /utf-8 /permissive-)
    set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT SpriteGridDemo)
else()
    target_compile_options(SpriteGridDemo PRIVATE -Wall -Wextra)
endif()

# Chép thư mục assets/ (sprites.png + sprites.json) cạnh file .exe sau mỗi lần build
add_custom_command(TARGET SpriteGridDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:SpriteGridDemo>/assets
)
