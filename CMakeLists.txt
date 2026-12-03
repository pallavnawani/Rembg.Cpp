# Rembgcpp — cross-platform CMake build.
#
#   Windows (MSVC 2022):
#     cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
#           -DOpenCV_DIR=third_party/opencv/build/x64/vc16/lib ^
#           -DREMBGCPP_ONNXRUNTIME_ROOT=third_party/onnxruntime
#     cmake --build build --config Release
#
#   Linux/macOS:
#     cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build
#
# Prefer scripts/build-windows.bat or build-windows.ps1 on Windows, which stage
# a ready-to-run dist/ folder with the required DLLs. See README-WINDOWS.md.

cmake_minimum_required(VERSION 3.16)
project(Rembgcpp VERSION 0.8.0 LANGUAGES CXX)

# ---- Options --------------------------------------------------------------
option(REMBGCPP_WITH_ML "Build with ONNX Runtime ML segmentation" ON)
set(REMBGCPP_ONNXRUNTIME_ROOT "" CACHE PATH "ONNX Runtime root directory (contains include/ or build/native/include and lib)")

# ---- Language -------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

# ---- OpenCV ---------------------------------------------------------------
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs)

# ---- Executable -----------------------------------------------------------
add_executable(Rembgcpp src/rembg.cpp)

target_include_directories(Rembgcpp PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(Rembgcpp PRIVATE ${OpenCV_LIBS})

if(MSVC)
    target_compile_options(Rembgcpp PRIVATE /EHsc /utf-8 /W3)
    target_compile_definitions(Rembgcpp PRIVATE
        NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS _WIN32_WINNT=0x0A00)
else()
    target_compile_options(Rembgcpp PRIVATE -Wall)
endif()

# ---- ONNX Runtime (optional ML) -------------------------------------------
if(REMBGCPP_WITH_ML)
    target_compile_definitions(Rembgcpp PRIVATE WITH_ML)

    set(_ort_roots "${REMBGCPP_ONNXRUNTIME_ROOT}")
    list(APPEND _ort_roots
        "${CMAKE_SOURCE_DIR}/third_party/onnxruntime"
        "${CMAKE_SOURCE_DIR}/third_party/onnxruntime-linux-x64-1.19.2"
        "${CMAKE_SOURCE_DIR}/third_party/onnxruntime-win-x64-1.19.2")

    find_path(ONNXRUNTIME_INCLUDE_DIR
        NAMES onnxruntime_cxx_api.h
        PATHS ${_ort_roots}
        PATH_SUFFIXES include onnxruntime include/onnxruntime build/native/include
        REQUIRED)

    find_library(ONNXRUNTIME_LIBRARY
        NAMES onnxruntime
        PATHS ${_ort_roots}
        PATH_SUFFIXES lib lib/x64 runtimes/win-x64/native runtimes/linux-x64/native runtimes/osx-arm64/native
        REQUIRED)

    message(STATUS "ONNX Runtime include: ${ONNXRUNTIME_INCLUDE_DIR}")
    message(STATUS "ONNX Runtime library: ${ONNXRUNTIME_LIBRARY}")

    target_include_directories(Rembgcpp PRIVATE ${ONNXRUNTIME_INCLUDE_DIR})
    target_link_libraries(Rembgcpp PRIVATE ${ONNXRUNTIME_LIBRARY})

    # ---- Windows: stage runtime DLLs next to the executable ---------------
    if(WIN32)
        get_filename_component(_ort_lib_dir "${ONNXRUNTIME_LIBRARY}" DIRECTORY)
        foreach(_dll onnxruntime.dll onnxruntime_providers_shared.dll onnxruntime_providers_cpu.dll)
            if(EXISTS "${_ort_lib_dir}/${_dll}")
                add_custom_command(TARGET Rembgcpp POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_ort_lib_dir}/${_dll}" "$<TARGET_FILE_DIR:Rembgcpp>")
            endif()
        endforeach()

        # OpenCV world DLL
        find_file(OPENCV_WORLD_DLL
            NAMES opencv_world4100.dll opencv_world.dll
            PATHS ${OpenCV_DIR}/../bin ${OpenCV_DIR}/bin "${OpenCV_DIR}/../../bin"
            NO_DEFAULT_PATH)
        if(OPENCV_WORLD_DLL)
            add_custom_command(TARGET Rembgcpp POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${OPENCV_WORLD_DLL}" "$<TARGET_FILE_DIR:Rembgcpp>")
        endif()
    endif()
endif()

# ---- Install --------------------------------------------------------------
install(TARGETS Rembgcpp RUNTIME DESTINATION bin)
