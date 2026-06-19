set(VIBRA_CORE_SOURCES
    ${CMAKE_SOURCE_DIR}/daemon/json_helpers.cpp
    ${CMAKE_SOURCE_DIR}/daemon/logger.cpp
    ${CMAKE_SOURCE_DIR}/daemon/protocol.cpp
    ${CMAKE_SOURCE_DIR}/daemon/recognition.cpp
    ${CMAKE_SOURCE_DIR}/daemon/shazam_client.cpp
    fingerprint.cpp
    algorithm/signature.cpp
    algorithm/frequency.cpp
    algorithm/signature_generator.cpp
    audio/wav.cpp
    audio/downsampler.cpp
    ${CMAKE_SOURCE_DIR}/third-party/kissfft/kiss_fft.c
    ${CMAKE_SOURCE_DIR}/third-party/kissfft/kiss_fftr.c
)

add_library(vibra_core STATIC ${VIBRA_CORE_SOURCES})

target_include_directories(vibra_core PUBLIC
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/lib
    ${CMAKE_SOURCE_DIR}/third-party/kissfft
)
target_compile_definitions(vibra_core PUBLIC kiss_fft_scalar=double)
target_compile_definitions(vibra_core PUBLIC VIBRA_VERSION="${PROJECT_VERSION}")

if(NOT MSVC)
    target_link_libraries(vibra_core PRIVATE m)
endif()

if(CURL_FOUND)
    target_compile_definitions(vibra_core PUBLIC VIBRA_HAVE_CURL)
    target_link_libraries(vibra_core PRIVATE CURL::libcurl)
endif()

if(VIBRA_HAVE_JSON_C_HEADER AND JSON_C_LIBRARY)
    target_compile_definitions(vibra_core PUBLIC VIBRA_HAVE_JSON_C)
    target_link_libraries(vibra_core PRIVATE ${JSON_C_LIBRARY})
endif()

set_target_properties(vibra_core PROPERTIES CXX_STANDARD 11)
