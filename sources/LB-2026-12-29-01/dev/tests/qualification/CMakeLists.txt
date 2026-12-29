cmake_minimum_required(VERSION 3.22)
project(luma_qualification_host LANGUAGES CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
get_filename_component(ROOT ../.. ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(qualification_core_test "${ROOT}/firmware/main/tests/qualification_core_test.cpp" "${ROOT}/firmware/main/qualification_core.cpp")
target_include_directories(qualification_core_test PRIVATE "${ROOT}/firmware/main")
foreach(component audio_dsp contracts control domain effects lifecycle network platform render resources storage)
    target_include_directories(qualification_core_test PRIVATE "${ROOT}/firmware/components/${component}/include")
endforeach()
target_compile_options(qualification_core_test PRIVATE -Os -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wsign-conversion -Werror -pedantic -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
target_link_options(qualification_core_test PRIVATE -fsanitize=address,undefined)
add_test(NAME qualification_core_test COMMAND qualification_core_test)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME qualification_native_header_manifest COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_header_manifest.py")
add_test(NAME qualification_build_boundary COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_build_boundary.py")
add_test(NAME qualification_reference_oracle COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/reference_oracle.py")
add_test(NAME qualification_core_mutants COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_core_mutants.py" "${CMAKE_CXX_COMPILER}")
add_test(NAME qualification_output_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_output_audit.py")
add_test(NAME qualification_audit_mutants COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_audit_mutants.py")

add_test(NAME qualification_toolchain_packages COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_toolchain_packages.py")

add_test(NAME qualification_native_dependencies COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_dependencies.py")

add_test(NAME qualification_run_host_qualification COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_run_host_qualification.py")

add_test(NAME qualification_evidence_batch COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_evidence_batch.py")

add_test(NAME qualification_native_direct_edges COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_direct_edges.py")

add_test(NAME qualification_native_symbols COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_symbols.py")

add_test(NAME qualification_sdk_abi_probe COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_sdk_abi_probe.py")

add_test(NAME qualification_esp_dsp_qualification COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_esp_dsp_qualification.py")

add_test(NAME qualification_libc_comparison COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_libc_comparison.py")

add_test(NAME qualification_native_image_content COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_image_content.py")

add_test(NAME qualification_native_research_batch COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_research_batch.py")

add_test(NAME qualification_native_runtime_archives COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_native_runtime_archives.py")
