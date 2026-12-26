# cmake/toolchain-aarch64.cmake
#
# Cross-compiling caspian-shell from an x86_64 host to aarch64.
#
# Prerequisites:
#   - an aarch64 cross toolchain with a sysroot that already contains
#     Qt 6.4.2 built for the device (e.g. the sysroot from your Armbian /
#     postmarketOS image, or a distro-built qt6 in the sysroot)
#   - a Qt 6 of the SAME version installed on the host for the build tools
#     (moc, rcc, qmlcachegen); point QT_HOST_PATH at it.
#
# Usage:
#   cmake -B build-cross -S . \
#         -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64.cmake \
#         -DCMAKE_SYSROOT=/path/to/device-sysroot \
#         -DQT_HOST_PATH=/opt/Qt/6.8.3/gcc_64
#
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# Adjust to your toolchain prefix, or override on the command line.
if(NOT DEFINED CMAKE_C_COMPILER)
    set(CMAKE_C_COMPILER   aarch64-linux-gnu-gcc)
endif()
if(NOT DEFINED CMAKE_CXX_COMPILER)
    set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
endif()

# The sysroot must contain the device's Qt 6 (qt6, cmake configs under
# usr/lib/aarch64-linux-gnu/cmake/Qt6 or usr/lib/cmake/Qt6).
set(CMAKE_SYSROOT "" CACHE PATH "Device sysroot with Qt6 + Kirigami")
set(CMAKE_FIND_ROOT_PATH ${CMAKE_SYSROOT})

# Search only inside the sysroot for libs/includes; do not fall back to
# the host /usr - that would silently link x86_64 artifacts.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# Build tools (moc/rcc/qmlcachegen) run on the HOST: point Qt6 at the
# host-side Qt of the same version via QT_HOST_PATH.
set(QT_HOST_PATH "" CACHE PATH "Host Qt 6.4.2 (gcc_64) for build tools")
