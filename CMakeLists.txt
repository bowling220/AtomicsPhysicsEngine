cmake_minimum_required(VERSION 3.20)
project(AtomicsSandbox LANGUAGES CXX)

# Headless sandbox module only. The game itself is built by native/build.bat.
# This project never compiles the engine, shaders or the Win32 program.
include(CTest)
add_subdirectory(native/sandbox)
