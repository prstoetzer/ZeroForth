# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.16)

project(zeroforth VERSION 1.0.1 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    set(ZF_DEVICE_DEFAULT ON)
else()
    set(ZF_DEVICE_DEFAULT OFF)
endif()
option(ZF_DEVICE "Build for the CardputerZero (framebuffer + evdev)" ${ZF_DEVICE_DEFAULT})
option(ZF_SDL "Include the SDL2 desktop window (desktop builds)" ON)
option(ZF_STUB_UI "Build without the LCD front end (core testing)" OFF)
set(ZF_DATA_DIR "/usr/share/zeroforth" CACHE STRING "Installed data directory")
set(ZF_DEB_REVISION "1" CACHE STRING "Debian package revision")
set(ZF_MAINTAINER "Paul Stoetzer <n8hm@arrl.net>" CACHE STRING "Debian package maintainer")

find_package(Threads REQUIRED)

# ---------------------------------------------------------------- embedded Forth sources
set(ZF_KERNEL "${CMAKE_CURRENT_SOURCE_DIR}/src/forth/kernel.fs")
set(ZF_GLOSSARY "${CMAKE_CURRENT_SOURCE_DIR}/docs/glossary.txt")
set(ZF_HELP "${CMAKE_CURRENT_SOURCE_DIR}/src/help.txt")
configure_file(src/forth/embed.S.in ${CMAKE_BINARY_DIR}/embed.S @ONLY)
set_source_files_properties(${CMAKE_BINARY_DIR}/embed.S PROPERTIES
    OBJECT_DEPENDS "${ZF_KERNEL};${ZF_GLOSSARY};${ZF_HELP}")

set(ZF_WARNINGS -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-format-truncation)

set(ZF_FORTH_SOURCES
    src/forth/vm.c
    src/forth/words_core.c
    src/forth/words_io.c
    src/forth/words_file.c
    src/forth/words_float.c
    src/forth/words_block.c
    src/forth/words_sys.c
    src/forth/words_tools.c
    ${CMAKE_BINARY_DIR}/embed.S)

set(ZF_UI_SOURCES
    src/main.c
    src/ui/lineedit.c
    src/ui/tty.c)

if(ZF_STUB_UI)
    list(APPEND ZF_UI_SOURCES src/stubs_core.c)
else()
    list(APPEND ZF_UI_SOURCES
        src/ui/fonts.c
        src/ui/term.c
        src/ui/screen.c
        src/ui/display.c
        src/ui/input.c
        src/ui/editor.c
        src/ui/ui.c
        src/forth/words_gfx.c
        src/forth/words_ui.c
        src/hw/audio.c
        src/hw/miniaudio_impl.c
        src/forth/words_sound.c
        src/forth/words_hw.c
        src/forth/words_net.c
        src/hw/stb_impl.c)
endif()

add_executable(zeroforth ${ZF_FORTH_SOURCES} ${ZF_UI_SOURCES})
target_include_directories(zeroforth PRIVATE src third_party/miniaudio third_party/stb)
target_compile_definitions(zeroforth PRIVATE ZF_DATA_DIR="${ZF_DATA_DIR}")
target_compile_options(zeroforth PRIVATE $<$<COMPILE_LANGUAGE:C>:${ZF_WARNINGS}>)
# The threaded-code engine dispatches better without global CSE.
set_source_files_properties(src/forth/vm.c PROPERTIES COMPILE_OPTIONS "-fno-gcse;-Wno-clobbered")
target_link_libraries(zeroforth PRIVATE Threads::Threads m ${CMAKE_DL_LIBS})

if(ZF_DEVICE)
    target_compile_definitions(zeroforth PRIVATE ZF_DEVICE=1)
elseif(ZF_SDL AND NOT ZF_STUB_UI)
    find_package(SDL2 REQUIRED)
    target_compile_definitions(zeroforth PRIVATE ZF_SDL=1)
    if(TARGET SDL2::SDL2)
        target_link_libraries(zeroforth PRIVATE SDL2::SDL2)
    else()
        target_include_directories(zeroforth PRIVATE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(zeroforth PRIVATE ${SDL2_LIBRARIES})
    endif()
endif()

# ---------------------------------------------------------------- tests
enable_testing()
# The test script runs the binary itself; when cross-compiling it goes
# through the emulator (qemu-user) that the toolchain file names.
set(ZF_RUNNER "")
if(CMAKE_CROSSCOMPILING_EMULATOR)
    string(REPLACE ";" " " ZF_RUNNER "${CMAKE_CROSSCOMPILING_EMULATOR}")
endif()
add_test(NAME zeroforth
    COMMAND ${CMAKE_COMMAND} -E env "ZF_RUNNER=${ZF_RUNNER}"
        sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-tests.sh $<TARGET_FILE:zeroforth>
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)

# ---------------------------------------------------------------- install layout (APPLaunch)
include(GNUInstallDirs)
install(TARGETS zeroforth RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT zeroforth)
install(DIRECTORY examples/ DESTINATION ${CMAKE_INSTALL_DATADIR}/zeroforth/examples
    COMPONENT zeroforth FILES_MATCHING PATTERN "*.fs")
install(DIRECTORY lib/ DESTINATION ${CMAKE_INSTALL_DATADIR}/zeroforth/lib
    COMPONENT zeroforth FILES_MATCHING PATTERN "*.fs" PATTERN "startup.fs" EXCLUDE)
install(FILES lib/startup.fs DESTINATION ${CMAKE_INSTALL_DATADIR}/zeroforth COMPONENT zeroforth OPTIONAL)
install(FILES packaging/zeroforth.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/APPLaunch/applications COMPONENT zeroforth)
install(FILES packaging/icon/zeroforth.png
    DESTINATION ${CMAKE_INSTALL_DATADIR}/APPLaunch/share/images COMPONENT zeroforth)
install(FILES README.md docs/MANUAL.md docs/glossary.txt packaging/copyright
    DESTINATION ${CMAKE_INSTALL_DOCDIR} COMPONENT zeroforth)

add_custom_target(deb
    COMMAND ${CMAKE_COMMAND} -E env
        ZF_VERSION=${PROJECT_VERSION} ZF_DEB_REVISION=${ZF_DEB_REVISION} "ZF_MAINTAINER=${ZF_MAINTAINER}"
        sh ${CMAKE_CURRENT_SOURCE_DIR}/packaging/build-deb.sh ${CMAKE_BINARY_DIR} ${CMAKE_BINARY_DIR}/dist
    DEPENDS zeroforth
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Building the ZeroForth Debian package"
    VERBATIM)
