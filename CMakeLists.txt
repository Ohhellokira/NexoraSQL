cmake_minimum_required(VERSION 3.21)
project(nexorasql VERSION 0.1.4 LANGUAGES C CXX)

configure_file(${CMAKE_SOURCE_DIR}/src/Version.h.in ${CMAKE_BINARY_DIR}/generated/Version.h @ONLY)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

if(MSVC)
    add_compile_options(/utf-8 /W3)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
endif()

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(vendor/SDL EXCLUDE_FROM_ALL)

add_library(volk STATIC vendor/volk/volk.c)
target_include_directories(volk PUBLIC vendor/volk vendor/Vulkan-Headers/include)
if(WIN32)
    target_compile_definitions(volk PUBLIC VK_USE_PLATFORM_WIN32_KHR)
endif()

add_library(imgui STATIC
    vendor/imgui/imgui.cpp
    vendor/imgui/imgui_draw.cpp
    vendor/imgui/imgui_tables.cpp
    vendor/imgui/imgui_widgets.cpp
    vendor/imgui/backends/imgui_impl_sdl3.cpp
    vendor/imgui/backends/imgui_impl_vulkan.cpp
)
target_include_directories(imgui PUBLIC vendor/imgui vendor/imgui/backends)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_VULKAN_USE_VOLK)
target_link_libraries(imgui PUBLIC SDL3::SDL3 volk)

add_library(sqlite3 STATIC vendor/sqlite/sqlite3.c)
target_include_directories(sqlite3 PUBLIC vendor/sqlite)

add_executable(nexorasql
    src/main.cpp
    src/App.cpp
    src/Database.cpp
    src/UI.cpp
    src/Settings.cpp
    src/Updater.cpp
    src/DesktopIntegration.cpp
)
target_include_directories(nexorasql PRIVATE src ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(nexorasql PRIVATE imgui sqlite3 SDL3::SDL3 volk)

find_package(Threads REQUIRED)
target_link_libraries(nexorasql PRIVATE Threads::Threads)
if(UNIX)
    target_link_libraries(nexorasql PRIVATE ${CMAKE_DL_LIBS})
    find_package(CURL REQUIRED)
    target_link_libraries(nexorasql PRIVATE CURL::libcurl)
endif()

if(WIN32)
    string(REPLACE "\\" "/" CMAKE_SOURCE_DIR_RC "${CMAKE_SOURCE_DIR}")
    configure_file(${CMAKE_SOURCE_DIR}/src/app.rc.in ${CMAKE_BINARY_DIR}/app.rc @ONLY)
    target_sources(nexorasql PRIVATE ${CMAKE_BINARY_DIR}/app.rc)
    target_link_libraries(nexorasql PRIVATE dwmapi winhttp)
    if(MSVC)
        target_link_options(nexorasql PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
endif()
