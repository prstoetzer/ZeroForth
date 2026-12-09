# SPDX-License-Identifier: MIT
#
# Cross toolchain for the CardputerZero (Raspberry Pi CM0, Cortex-A53, arm64).
#
#   cmake -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
#
# With CP0_SYSROOT pointing at a Debian trixie arm64 sysroot (for example the
# CardputerZero BSP from the Template project), clang builds against the
# target's own glibc and libstdc++. Without it, the distribution's
# aarch64-linux-gnu-gcc cross compiler and its libraries are used (Debian:
# apt install crossbuild-essential-arm64).

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(CP0_SYSROOT "$ENV{CP0_SYSROOT}" CACHE PATH "Debian trixie arm64 sysroot (optional)")

if(CP0_SYSROOT)
    find_program(CP0_CLANG NAMES clang REQUIRED)
    find_program(CP0_CLANGXX NAMES clang++ REQUIRED)
    set(CMAKE_C_COMPILER ${CP0_CLANG})
    set(CMAKE_CXX_COMPILER ${CP0_CLANGXX})
    set(CMAKE_ASM_COMPILER ${CP0_CLANG})
    set(CMAKE_C_COMPILER_TARGET aarch64-linux-gnu)
    set(CMAKE_CXX_COMPILER_TARGET aarch64-linux-gnu)
    set(CMAKE_ASM_COMPILER_TARGET aarch64-linux-gnu)
    set(CMAKE_SYSROOT ${CP0_SYSROOT})
    set(CMAKE_EXE_LINKER_FLAGS_INIT "-fuse-ld=lld")
    set(CMAKE_SHARED_LINKER_FLAGS_INIT "-fuse-ld=lld")
    set(CP0_QEMU_LD_PREFIX ${CP0_SYSROOT})
else()
    set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
    set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
    set(CP0_QEMU_LD_PREFIX /usr/aarch64-linux-gnu)
endif()

set(CMAKE_C_FLAGS_INIT "-mcpu=cortex-a53")
set(CMAKE_CXX_FLAGS_INIT "-mcpu=cortex-a53")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Lets `ctest` run the unit tests under qemu-user when it is installed.
find_program(CP0_QEMU NAMES qemu-aarch64-static qemu-aarch64)
if(CP0_QEMU)
    set(CMAKE_CROSSCOMPILING_EMULATOR ${CP0_QEMU} -L ${CP0_QEMU_LD_PREFIX})
endif()
