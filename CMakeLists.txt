cmake_minimum_required(VERSION 3.10)
project(IcecastStreamer)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
find_package(Qt5 COMPONENTS Widgets REQUIRED)


pkg_check_modules(PIPEWIRE REQUIRED IMPORTED_TARGET libpipewire-0.3)
pkg_check_modules(SHOUT REQUIRED IMPORTED_TARGET shout)
pkg_check_modules(OGG REQUIRED IMPORTED_TARGET ogg)
pkg_check_modules(VORBIS REQUIRED IMPORTED_TARGET vorbis vorbisenc)

add_executable(IcecastStreamer
    main.cpp
    mainwindow.cpp
    streamer.cpp  # <-- Change here
    shout_handler.cpp
    adaptive_buffer.cpp
)

target_link_libraries(IcecastStreamer PRIVATE
    Qt5::Widgets
    Threads::Threads
    PkgConfig::PIPEWIRE
    PkgConfig::SHOUT
    PkgConfig::OGG
    PkgConfig::VORBIS
)
