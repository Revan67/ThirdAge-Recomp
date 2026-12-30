cmake_minimum_required(VERSION 3.20)
project(thirdage_audio_resource_test C)
add_executable(audio_resource_test test_model.c)
target_include_directories(audio_resource_test PRIVATE ../../src ../../vendor/xboxrecomp/src/apu)
enable_testing()
add_test(NAME audio_resource_test COMMAND audio_resource_test)

add_executable(save_flush_test test_save_flush.c)
target_include_directories(save_flush_test PRIVATE ../../vendor/xboxrecomp/src/kernel ../../vendor/xboxrecomp/src)
add_test(NAME save_flush_test COMMAND save_flush_test)

add_executable(audio_gp_writer_guard_test test_gp_writer_guard.c)
target_include_directories(audio_gp_writer_guard_test PRIVATE ../../src)
add_test(NAME audio_gp_writer_guard_test COMMAND audio_gp_writer_guard_test)

add_executable(audio_gp_live_progress_test test_gp_live_progress.c)
target_compile_features(audio_gp_live_progress_test PRIVATE c_std_11)
target_include_directories(audio_gp_live_progress_test PRIVATE ../../src ../../vendor/xboxrecomp/src/apu/dsp)
add_test(NAME audio_gp_live_progress_test COMMAND audio_gp_live_progress_test)
