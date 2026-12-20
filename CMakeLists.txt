cmake_minimum_required(VERSION 3.24)

project(VideoSaver VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static CRT: link the static Microsoft runtime so the resulting .scr has no
# runtime DLL dependencies (required by the x64-windows-static triplet).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Windows screensaver: emit a .scr executable.
set(CMAKE_EXECUTABLE_SUFFIX ".scr")

# Find wxWidgets.
#
# We deliberately use CONFIG mode (imported wx::* targets) instead of the
# classic module mode `find_package(wxWidgets COMPONENTS core base adv media
# REQUIRED)`. vcpkg's wxwidgets port documents CONFIG mode as the supported
# way to consume it:
#
#     find_package(wxWidgets CONFIG REQUIRED)
#     target_link_libraries(main PRIVATE wx::core wx::base)
#
# The exported targets carry their transitive link dependencies (pcre2, zlib,
# libjpeg-turbo, libpng, tiff, expat, libwebp, OpenGL, NanoSVG, ...), which is
# required to link a static x64-windows-static build without missing symbols.
#
# The media component is enabled by the "media" feature in vcpkg.json, which
# turns on wxUSE_MEDIACTRL and produces the wx::media target.
find_package(wxWidgets CONFIG REQUIRED)

add_executable(VideoSaver WIN32
    src/main.cpp
    src/Config.cpp
    src/MediaScanner.cpp
    src/PhotoPanel.cpp
    src/SlideshowController.cpp
    src/ScreensaverFrame.cpp
    src/SetupDialog.cpp
)

target_include_directories(VideoSaver PRIVATE src)

# NOMINMAX prevents windows.h min/max macros from clobbering std::min/std::max
# (used by the image scaling code). UNICODE/_UNICODE match wxWidgets' MSW build.
target_compile_definitions(VideoSaver PRIVATE
    NOMINMAX
    UNICODE
    _UNICODE
)

# Single target_link_libraries with the keyword signature.
target_link_libraries(VideoSaver PRIVATE
    wx::base
    wx::core
    wx::adv
    wx::media
)
