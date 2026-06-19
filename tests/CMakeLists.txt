add_executable(vibra_unit_tests
    test_main.cpp
    fingerprint_test.cpp
    json_helpers_test.cpp
    logger_test.cpp
    protocol_test.cpp
    recognition_test.cpp
    shazam_client_test.cpp
    algorithm/frequency_test.cpp
    algorithm/signature_generator_test.cpp
    algorithm/signature_test.cpp
    audio/byte_control_test.cpp
    audio/downsampler_test.cpp
    audio/wav_test.cpp
    utils/base64_test.cpp
    utils/crc32_test.cpp
    utils/fft_test.cpp
    utils/ring_buffer_test.cpp
)

target_include_directories(vibra_unit_tests PRIVATE
    ${PROJECT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/lib
    ${PROJECT_SOURCE_DIR}/tests
    ${PROJECT_SOURCE_DIR}/third-party/kissfft
)
target_compile_definitions(vibra_unit_tests PRIVATE kiss_fft_scalar=double)
target_link_libraries(vibra_unit_tests PRIVATE
    vibra_core
)

add_test(NAME vibra_unit_tests COMMAND vibra_unit_tests)
