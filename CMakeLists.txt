cmake_minimum_required(VERSION 3.16)
project(spectrum_analyzer VERSION 3.2.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(BUILD_TESTING "Build the C++ and Python test suite" OFF)
include(CTest)
option(BUILD_BENCHMARKS "Build the single-thread FFT comparison" OFF)

find_package(PNG 1.6 REQUIRED)
find_path(FFTW3_INCLUDE_DIR fftw3.h)
find_library(FFTW3_LIBRARY NAMES fftw3)
find_path(SNDFILE_INCLUDE_DIR sndfile.h)
find_library(SNDFILE_LIBRARY NAMES sndfile)
if(NOT FFTW3_INCLUDE_DIR OR NOT FFTW3_LIBRARY OR NOT SNDFILE_INCLUDE_DIR OR NOT SNDFILE_LIBRARY)
    message(FATAL_ERROR "Install the FFTW3 (double) and libsndfile development packages")
endif()

configure_file(include/version.hpp.in include/version.hpp @ONLY)
add_library(spectrum_lib src/audio_processor.cpp src/spectrogram.cpp src/note_utils.cpp)
target_include_directories(spectrum_lib PUBLIC
    "${CMAKE_CURRENT_BINARY_DIR}/include" "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${FFTW3_INCLUDE_DIR}" "${SNDFILE_INCLUDE_DIR}")
target_link_libraries(spectrum_lib PUBLIC "${FFTW3_LIBRARY}" "${SNDFILE_LIBRARY}" PNG::PNG)

add_executable(spectrum_analyzer src/main.cpp)
target_link_libraries(spectrum_analyzer PRIVATE spectrum_lib)
add_custom_command(TARGET spectrum_analyzer POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E create_symlink
    "$<TARGET_FILE_NAME:spectrum_analyzer>" "$<TARGET_FILE_DIR:spectrum_analyzer>/msa")
install(TARGETS spectrum_analyzer RUNTIME DESTINATION bin)
install(PROGRAMS "$<TARGET_FILE_DIR:spectrum_analyzer>/msa" DESTINATION bin)

if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
    add_executable(spectrum_test tests/test_main.cpp tests/test_stream.cpp)
    if(TARGET GTest::gtest_main)
        target_link_libraries(spectrum_test PRIVATE spectrum_lib GTest::gtest_main)
    else()
        target_link_libraries(spectrum_test PRIVATE spectrum_lib GTest::Main GTest::GTest)
    endif()
    include(GoogleTest)
    gtest_discover_tests(spectrum_test)
    add_test(NAME cli_png COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli.py" "$<TARGET_FILE:spectrum_analyzer>")
endif()

if(BUILD_BENCHMARKS)
    add_executable(fft_bench benchmarks/fft.cpp)
    target_link_libraries(fft_bench PRIVATE spectrum_lib)
endif()
