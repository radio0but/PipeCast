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

# Native Linux packages install only PipeCast and its desktop entry.
# Runtime library dependencies are resolved by each distribution.
set_target_properties(IcecastStreamer PROPERTIES OUTPUT_NAME pipecast)
install(TARGETS IcecastStreamer RUNTIME DESTINATION bin)
install(FILES packaging/pipecast.desktop DESTINATION share/applications)
set(CPACK_PACKAGE_NAME "pipecast")
set(CPACK_PACKAGE_VERSION "0.1.0")
set(CPACK_PACKAGE_CONTACT "PipeCast maintainers <radio0but@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "PipeWire stereo audio streaming to Icecast")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/radio0but/PipeCast")
set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "pipewire")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE "Unspecified")
set(CPACK_RPM_PACKAGE_REQUIRES "pipewire")
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
include(CPack)
