cmake_minimum_required(VERSION 3.20)
project(thirdage_native_input_test C)
add_executable(native_input_test test_model.c)
target_include_directories(native_input_test PRIVATE ../../src)
