idf_component_register(SRCS "qualification_main.cpp" "qualification_core.cpp"
    PRIV_REQUIRES audio_dsp contracts control domain effects lifecycle network platform render resources storage log esp_driver_rmt esp_driver_i2s
    REQUIRED_IDF_TARGETS esp32)
set_target_properties(${COMPONENT_LIB} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
# GCC diagnostic-only include tree from the actual native qualification compile.
# The read-only guard consumes Ninja's per-job buffered trace; no compiler replay.
target_compile_options(${COMPONENT_LIB} PRIVATE -std=c++20 -fno-exceptions -fno-rtti -H)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LUMA_QUALIFICATION_ONLY=1)
# Only the explicitly requested alternate SDK libc emits this marker.
if(LUMA_QUALIFICATION_LIBC STREQUAL "newlib")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LUMA_QUALIFICATION_NEWLIB=1)
endif()
# Qualification-only experiment marker: absent on the canonical size profile.
if(LUMA_QUALIFICATION_OPTIMIZATION STREQUAL "performance")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE LUMA_QUALIFICATION_PERFORMANCE=1)
endif()
