# SPDX-License-Identifier: MIT
cmake_minimum_required(VERSION 3.20)
project(main_signal_tests LANGUAGES CXX)
enable_testing()
add_executable(signal_test signal_test.cpp ../src/modules/signal.cpp)
target_compile_features(signal_test PRIVATE cxx_std_20)
target_include_directories(signal_test PRIVATE
    signal_stubs stubs
    ../managed_components/nabtools/include
    ../managed_components/nacboruiforlvgl/include)
if(MSVC)
    target_compile_options(signal_test PRIVATE /utf-8 /W4)
endif()
add_test(NAME signal_test COMMAND signal_test)

add_executable(boot_service_test boot_service_test.cpp ../src/modules/boot_service.cpp)
target_compile_features(boot_service_test PRIVATE cxx_std_20)
target_include_directories(boot_service_test PRIVATE
    boot_service_stubs stubs
    ../managed_components/nabtools/include
    ../managed_components/nacboruiforlvgl/include)
if(MSVC)
    target_compile_options(boot_service_test PRIVATE /utf-8 /W4)
endif()
add_test(NAME boot_service_test COMMAND boot_service_test)
add_test(NAME boot_service_select_failure COMMAND boot_service_test fail)
