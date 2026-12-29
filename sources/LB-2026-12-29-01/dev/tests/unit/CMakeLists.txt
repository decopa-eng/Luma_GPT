cmake_minimum_required(VERSION 3.20)
project(luma_host_contract_tests LANGUAGES CXX)
include(CTest)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(LUMA_HOST_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)
function(luma_contract_test target source)
    add_executable(${target} ${source})
    set_target_properties(${target} PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(${target} PRIVATE ../../firmware/components/contracts/include)
    target_compile_options(${target} PRIVATE -Os -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wsign-conversion -Werror)
    if(LUMA_HOST_SANITIZERS)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
    add_test(NAME ${target} COMMAND ${target})
endfunction()
luma_contract_test(checked_arithmetic_test checked_arithmetic_test.cpp)
luma_contract_test(result_test result_test.cpp)
luma_contract_test(device_capabilities_test device_capabilities_test.cpp)
luma_contract_test(reference_board_profile_test reference_board_profile_test.cpp)
luma_contract_test(control_stamp_test control_stamp_test.cpp)
luma_contract_test(bounded_queue_test bounded_queue_test.cpp)
luma_contract_test(reservation_ledger_test reservation_ledger_test.cpp)
target_include_directories(reservation_ledger_test PRIVATE ../../firmware/components/resources/include)
luma_contract_test(virtual_clock_test virtual_clock_test.cpp)
target_include_directories(virtual_clock_test PRIVATE ../../simulator/include ../../firmware/components/resources/include)
luma_contract_test(light_intent_owner_test light_intent_owner_test.cpp)
target_include_directories(light_intent_owner_test PRIVATE ../../firmware/components/control/include)
luma_contract_test(light_scene_owner_test light_scene_owner_test.cpp)
target_include_directories(light_scene_owner_test PRIVATE ../../firmware/components/control/include)
luma_contract_test(tx_lease_test tx_lease_test.cpp)
luma_contract_test(virtual_led_test virtual_led_test.cpp)
target_include_directories(virtual_led_test PRIVATE ../../simulator/include)

luma_contract_test(virtual_storage_test virtual_storage_test.cpp)
target_include_directories(virtual_storage_test PRIVATE ../../simulator/include)

luma_contract_test(virtual_microphone_test virtual_microphone_test.cpp)
target_include_directories(virtual_microphone_test PRIVATE ../../simulator/include ../../firmware/components/audio_dsp/include)

luma_contract_test(virtual_network_test virtual_network_test.cpp)
target_include_directories(virtual_network_test PRIVATE ../../simulator/include ../../firmware/components/control/include)

luma_contract_test(fixed_byte_pool_test fixed_byte_pool_test.cpp)
target_include_directories(fixed_byte_pool_test PRIVATE ../../simulator/include ../../firmware/components/resources/include)

luma_contract_test(frame_slot_test frame_slot_test.cpp)
target_include_directories(frame_slot_test PRIVATE ../../firmware/components/render/include ../../firmware/components/control/include)

luma_contract_test(virtual_board_test virtual_board_test.cpp)
target_include_directories(virtual_board_test PRIVATE ../../simulator/include)

luma_contract_test(registry_test registry_test.cpp)
target_include_directories(registry_test PRIVATE ../../firmware/components/effects/include)

luma_contract_test(color_mapping_test color_mapping_test.cpp)
target_include_directories(color_mapping_test PRIVATE ../../firmware/components/domain/include)

luma_contract_test(basic_effects_test basic_effects_test.cpp)
target_include_directories(basic_effects_test PRIVATE ../../firmware/components/domain/include ../../firmware/components/effects/include)

luma_contract_test(power_governor_test power_governor_test.cpp)
target_include_directories(power_governor_test PRIVATE ../../firmware/components/render/include ../../firmware/components/domain/include ../../firmware/components/effects/include)

luma_contract_test(frame_pacer_test frame_pacer_test.cpp)
target_include_directories(frame_pacer_test PRIVATE ../../firmware/components/render/include ../../firmware/components/control/include ../../firmware/components/domain/include ../../firmware/components/effects/include ../../simulator/include)

luma_contract_test(output_coordinator_test output_coordinator_test.cpp)
target_include_directories(output_coordinator_test PRIVATE ../../firmware/components/render/include ../../firmware/components/control/include ../../simulator/include)

# Host-only architecture guard, backed by the actual generated compile database.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
get_filename_component(LUMA_ROOT ../.. ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME host_include_guard COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tools/architecture_guard/host_includes.py"
    --root "${LUMA_ROOT}" --database "${CMAKE_BINARY_DIR}/compile_commands.json"
    --compiler "${CMAKE_CXX_COMPILER}")
add_test(NAME host_include_guard_fixtures COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tools/architecture_guard/test_host_includes.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME virtual_led_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_virtual_led_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME light_scene_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_light_scene_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME virtual_storage_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_virtual_storage_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME virtual_microphone_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_virtual_microphone_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME virtual_network_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_virtual_network_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME fixed_byte_pool_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_fixed_byte_pool_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME frame_slot_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_frame_slot_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME virtual_board_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_virtual_board_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME registry_fixtures COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_registry_fixtures.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}" $<TARGET_FILE:registry_test>)
add_test(NAME color_mapping_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_color_mapping_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME basic_effects_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_basic_effects_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME power_governor_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_power_governor_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME frame_pacer_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_frame_pacer_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")
add_test(NAME output_coordinator_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_output_coordinator_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

luma_contract_test(ws2812_wire_test ws2812_wire_test.cpp)
target_include_directories(ws2812_wire_test PRIVATE ../../firmware/components/platform/include)
add_test(NAME ws2812_wire_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_ws2812_wire_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

luma_contract_test(output_driver_test output_driver_test.cpp)
target_include_directories(output_driver_test PRIVATE ../../firmware/components/platform/include ../../firmware/components/render/include)
add_test(NAME output_wire_driver_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_output_wire_driver_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

find_package(Threads REQUIRED)
luma_contract_test(native_output_inbox_test native_output_inbox_test.cpp)
target_include_directories(native_output_inbox_test PRIVATE ../../firmware/components/platform/include)
target_link_libraries(native_output_inbox_test PRIVATE Threads::Threads)
add_test(NAME native_output_inbox_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_native_output_inbox_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only app-private composition test; never a firmware translation unit.
luma_contract_test(output_owner_test ../../firmware/main/tests/output_owner_test.cpp)
target_include_directories(output_owner_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/render/include)
add_test(NAME output_owner_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_output_owner_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only app composition with a synthetic native backend.
luma_contract_test(leased_output_port_test ../../firmware/main/tests/leased_output_port_test.cpp)
target_include_directories(leased_output_port_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/render/include ../../firmware/components/resources/include)
target_link_libraries(leased_output_port_test PRIVATE Threads::Threads)
add_test(NAME leased_output_port_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_leased_output_port_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only runtime/maintenance integration with synthetic native proofs.
luma_contract_test(runtime_scheduler_test ../../firmware/main/tests/runtime_scheduler_test.cpp)
target_include_directories(runtime_scheduler_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/render/include ../../firmware/components/resources/include)
target_link_libraries(runtime_scheduler_test PRIVATE Threads::Threads)
add_test(NAME runtime_scheduler_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_runtime_scheduler_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only held maintenance and audio ownership integration.
luma_contract_test(maintenance_interlock_test ../../firmware/main/tests/maintenance_interlock_test.cpp)
target_include_directories(maintenance_interlock_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/render/include ../../firmware/components/resources/include)
target_link_libraries(maintenance_interlock_test PRIVATE Threads::Threads)
add_test(NAME maintenance_interlock_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_maintenance_interlock_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only capture ingress with synthetic normalized I2S words.
luma_contract_test(audio_ingress_test ../../firmware/main/tests/audio_ingress_test.cpp)
target_include_directories(audio_ingress_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include)
target_link_libraries(audio_ingress_test PRIVATE Threads::Threads)
add_test(NAME audio_ingress_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_audio_ingress_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only streaming DSP preparation, Float64 oracle and feature mailbox.
luma_contract_test(audio_stream_test ../../firmware/main/tests/audio_stream_test.cpp)
target_include_directories(audio_stream_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include)
target_link_libraries(audio_stream_test PRIVATE Threads::Threads)
add_test(NAME audio_stream_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_audio_stream_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only fixed-point spectral reference and independent Float64 DFT oracle.
luma_contract_test(audio_spectral_test ../../firmware/main/tests/audio_spectral_test.cpp)
target_include_directories(audio_spectral_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include)
add_test(NAME audio_spectral_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_audio_spectral_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only feature consumption, candidate filter oracle and audio TX integration.
luma_contract_test(audio_consumer_test ../../firmware/main/tests/audio_consumer_test.cpp)
target_include_directories(audio_consumer_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include)
target_link_libraries(audio_consumer_test PRIVATE Threads::Threads)
luma_contract_test(audio_dispatch_test ../../firmware/main/tests/audio_dispatch_test.cpp)
target_include_directories(audio_dispatch_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include)
target_link_libraries(audio_dispatch_test PRIVATE Threads::Threads)
add_test(NAME audio_consumer_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_audio_consumer_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only modulation cadence invariance and repeated feature stamp checks.
luma_contract_test(audio_modulation_timing_test audio_modulation_timing_test.cpp)
target_include_directories(audio_modulation_timing_test PRIVATE ../../firmware/components/render/include)
add_test(NAME audio_modulation_timing_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_audio_modulation_timing_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only same-runtime capture restart and native proof lifetime.
luma_contract_test(audio_restart_test ../../firmware/main/tests/audio_restart_test.cpp)
target_include_directories(audio_restart_test PRIVATE ../../firmware/main ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include)
target_link_libraries(audio_restart_test PRIVATE Threads::Threads)
add_test(NAME audio_restart_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_audio_restart_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only trusted consent and bounded owner command admission.
luma_contract_test(consent_admission_test ../../firmware/main/tests/consent_admission_test.cpp)
target_include_directories(consent_admission_test PRIVATE ../../firmware/main ../../firmware/components/resources/include ../../firmware/components/control/include)
add_test(NAME consent_admission_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_consent_admission_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only scoped request admission and real logical intent ledger transaction.
luma_contract_test(scoped_transaction_test ../../firmware/main/tests/scoped_transaction_test.cpp)
target_include_directories(scoped_transaction_test PRIVATE ../../firmware/main ../../firmware/components/resources/include ../../firmware/components/control/include)
add_test(NAME scoped_transaction_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_scoped_transaction_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only integrated runtime control and TX-free logical scene transaction.
luma_contract_test(runtime_control_test ../../firmware/main/tests/runtime_control_test.cpp)
target_include_directories(runtime_control_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include)
target_link_libraries(runtime_control_test PRIVATE Threads::Threads)
add_test(NAME runtime_control_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_runtime_control_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Host-only stable runtime root, restricted endpoints and destruction accounting.
luma_contract_test(runtime_root_test ../../firmware/main/tests/runtime_root_test.cpp)
target_include_directories(runtime_root_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include ../../firmware/components/domain/include ../../firmware/components/effects/include ../../firmware/components/storage/include)
target_link_libraries(runtime_root_test PRIVATE Threads::Threads)
# Keep all 24 exact Root mutants, but bound compile-heavy groups so each
# compiler-backed CTest remains independently auditable under CI contention.
foreach(_root_first 0 6 12 18)
    math(EXPR _root_last "${_root_first} + 6")
    add_test(NAME runtime_root_mutants_${_root_first}_${_root_last}
        COMMAND "${Python3_EXECUTABLE}"
        "${LUMA_ROOT}/tests/unit/test_runtime_root_mutants.py"
        "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}" "${_root_first}" "${_root_last}")
endforeach()

# Host-only generated-slot renderer, exact pacing and root audio/scene faults.
luma_contract_test(generated_render_test generated_render_test.cpp)
target_include_directories(generated_render_test PRIVATE ../../firmware/components/domain/include ../../firmware/components/effects/include ../../firmware/components/render/include)
add_test(NAME generated_render_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_generated_render_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Versioned effect selection, prepared-state transaction and real portable wire fixture.
luma_contract_test(effect_scene_transaction_test ../../firmware/main/tests/effect_scene_transaction_test.cpp)
target_include_directories(effect_scene_transaction_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include ../../firmware/components/domain/include ../../firmware/components/effects/include)
target_link_libraries(effect_scene_transaction_test PRIVATE Threads::Threads)
add_test(NAME effect_scene_transaction_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_effect_scene_transaction_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Deterministic fixed-point animation, seed/time oracle and exact negative probes.
luma_contract_test(animated_effects_test animated_effects_test.cpp)
target_include_directories(animated_effects_test PRIVATE ../../firmware/components/domain/include ../../firmware/components/effects/include)
add_test(NAME animated_effects_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_animated_effects_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Bounded segment mapping, owned palette and exact scene/admission probes.
luma_contract_test(segmented_effects_test segmented_effects_test.cpp)
target_include_directories(segmented_effects_test PRIVATE ../../firmware/components/domain/include ../../firmware/components/effects/include)
add_test(NAME segmented_effects_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_segmented_effects_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Compact owned command storage; app-private test stays in app test tree.
luma_contract_test(compact_command_test ../../firmware/main/tests/compact_command_test.cpp)
target_include_directories(compact_command_test PRIVATE ../../firmware/main)
add_test(NAME compact_command_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_compact_command_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Independent owned segment styles and complete scene identity probes.
luma_contract_test(independent_segments_test independent_segments_test.cpp)
target_include_directories(independent_segments_test PRIVATE ../../firmware/components/domain/include ../../firmware/components/effects/include)
add_test(NAME independent_segments_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_independent_segments_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Candidate data-only preset codec and host storage fault composition.
luma_contract_test(scene_preset_test scene_preset_test.cpp)
luma_contract_test(preset_storage_test preset_storage_test.cpp)
target_include_directories(preset_storage_test PRIVATE ../../simulator/include)
add_test(NAME scene_preset_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_scene_preset_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Bounded candidate catalog and ordinary host generation fault composition.
luma_contract_test(preset_catalog_test preset_catalog_test.cpp)
target_include_directories(preset_catalog_test PRIVATE ../../simulator/include)
add_test(NAME preset_catalog_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_catalog_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Generation-bound trusted preset storage owner and ordinary host port faults.
luma_contract_test(preset_store_test preset_store_test.cpp)
target_include_directories(preset_store_test PRIVATE ../../firmware/components/storage/include ../../simulator/include)
add_test(NAME preset_store_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_store_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Authorized cold-path catalog access / real logical command owner fixture.
luma_contract_test(preset_catalog_access_test ../../firmware/main/tests/preset_catalog_access_test.cpp)
target_include_directories(preset_catalog_access_test PRIVATE ../../firmware/main ../../firmware/components/storage/include ../../firmware/components/control/include ../../firmware/components/resources/include)
add_test(NAME preset_catalog_access_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_catalog_access_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Exact owned preset reference and fail-closed command capability candidate.
luma_contract_test(preset_reference_test ../../firmware/main/tests/preset_reference_test.cpp)
target_include_directories(preset_reference_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/resources/include)
add_test(NAME preset_reference_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_reference_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Portable retained preset history selector and independent write-cut fixture.
luma_contract_test(preset_history_test preset_history_test.cpp)
target_include_directories(preset_history_test PRIVATE ../../firmware/components/storage/include)
add_test(NAME preset_history_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_history_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Serialized retained preset history port and independent floor fault model.
luma_contract_test(preset_history_port_test preset_history_port_test.cpp)
target_include_directories(preset_history_port_test PRIVATE ../../firmware/components/storage/include)
add_test(NAME preset_history_port_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_history_port_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Image/schema-tagged portable OTA handoff with independent history floor fixture.
luma_contract_test(ota_handoff_test ota_handoff_test.cpp)
target_include_directories(ota_handoff_test PRIVATE ../../firmware/components/lifecycle/include ../../firmware/components/storage/include)
add_test(NAME ota_handoff_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_ota_handoff_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Portable signed-manifest codec and pending-boot admission policy fixture.
luma_contract_test(ota_admission_test ota_admission_test.cpp)
target_include_directories(ota_admission_test PRIVATE ../../firmware/components/lifecycle/include)
add_test(NAME ota_admission_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_ota_admission_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Same-lease signed OTA handoff, recovery and fail-closed policy fixture.
luma_contract_test(signed_ota_handoff_test signed_ota_handoff_test.cpp)
target_include_directories(signed_ota_handoff_test PRIVATE ../../firmware/components/lifecycle/include ../../firmware/components/storage/include)
add_test(NAME signed_ota_handoff_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_signed_ota_handoff_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Portable inactive-slot installer and byte-write/boot fault fixture.
luma_contract_test(ota_install_test ota_install_test.cpp)
target_include_directories(ota_install_test PRIVATE ../../firmware/components/lifecycle/include)
add_test(NAME ota_install_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_ota_install_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Shared host installer-to-signed-handoff and selected-boot reconciliation fixture.
luma_contract_test(ota_install_handoff_test ota_install_handoff_test.cpp)
target_include_directories(ota_install_handoff_test PRIVATE ../../firmware/components/lifecycle/include ../../firmware/components/storage/include)
add_test(NAME ota_install_handoff_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_ota_install_handoff_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Durable original install-intent binding and actual bound OTA fixture.
luma_contract_test(ota_intent_test ota_intent_test.cpp)
target_include_directories(ota_intent_test PRIVATE ../../firmware/components/lifecycle/include ../../firmware/components/storage/include)
add_test(NAME ota_intent_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_ota_intent_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Read-only current ready observation after independently proven ticket retirement.
luma_contract_test(retired_ready_test retired_ready_test.cpp)
target_include_directories(retired_ready_test PRIVATE ../../firmware/components/lifecycle/include)
add_test(NAME retired_ready_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_retired_ready_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Exact rotating original-intent journal and successive OTA host fixture.
luma_contract_test(intent_journal_test intent_journal_test.cpp)
target_include_directories(intent_journal_test PRIVATE ../../firmware/components/lifecycle/include)
luma_contract_test(intent_journal_ota_test intent_journal_ota_test.cpp)
target_include_directories(intent_journal_ota_test PRIVATE ../../firmware/components/lifecycle/include)
add_test(NAME intent_journal_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_intent_journal_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Actual catalog-owner mount and forward continuity across successive bound OTA.
luma_contract_test(preset_history_continuity_test preset_history_continuity_test.cpp)
target_include_directories(preset_history_continuity_test PRIVATE ../../firmware/components/lifecycle/include ../../firmware/components/storage/include)
add_test(NAME preset_history_continuity_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_history_continuity_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Host-only SHA-256 oracle for bounded checkpoint continuity; never firmware.
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
luma_contract_test(history_checkpoint_test history_checkpoint_test.cpp)
target_include_directories(history_checkpoint_test PRIVATE ../../firmware/components/lifecycle/include ../../firmware/components/storage/include)
target_link_libraries(history_checkpoint_test PRIVATE OpenSSL::Crypto)
add_test(NAME history_checkpoint_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_history_checkpoint_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Exact group-run renderer regression and targeted runtime mutants.
luma_contract_test(grouped_render_test grouped_render_test.cpp)
target_include_directories(grouped_render_test PRIVATE ../../firmware/components/domain/include ../../firmware/components/effects/include)
add_test(NAME grouped_render_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_grouped_render_mutants.py"
    "${LUMA_ROOT}" "${CMAKE_CXX_COMPILER}")

# Qualification-only native/host shared core; no ESP-IDF shim.
luma_contract_test(qualification_core_test ../../firmware/main/tests/qualification_core_test.cpp)
target_sources(qualification_core_test PRIVATE ../../firmware/main/qualification_core.cpp)
target_include_directories(qualification_core_test PRIVATE ../../firmware/main)
foreach(component audio_dsp contracts control domain effects lifecycle network platform render resources storage)
    target_include_directories(qualification_core_test PRIVATE "../../firmware/components/${component}/include")
endforeach()
add_test(NAME qualification_native_header_manifest COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_header_manifest.py")
add_test(NAME qualification_build_boundary COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_build_boundary.py")
add_test(NAME qualification_reference_oracle COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/reference_oracle.py")
add_test(NAME qualification_core_mutants COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_core_mutants.py" "${CMAKE_CXX_COMPILER}")

# Host-only structural build-output checker; no fake SDK or target execution.
add_test(NAME qualification_output_audit COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_output_audit.py")
add_test(NAME qualification_audit_mutants COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_audit_mutants.py")

# Tagged catalog-reference bridge; product RuntimeRoot capability remains off.
luma_contract_test(preset_reference_bridge_test ../../firmware/main/tests/preset_reference_bridge_test.cpp)
target_include_directories(preset_reference_bridge_test PRIVATE ../../firmware/main ../../firmware/components/storage/include ../../firmware/components/control/include ../../firmware/components/resources/include)
add_test(NAME preset_reference_bridge_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_preset_reference_bridge_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Actual applied scene owner association and final reference revalidation.
luma_contract_test(scene_reference_commit_test ../../firmware/main/tests/scene_reference_commit_test.cpp)
target_include_directories(scene_reference_commit_test PRIVATE ../../firmware/main ../../firmware/components/storage/include ../../firmware/components/control/include ../../firmware/components/resources/include ../../firmware/components/domain/include ../../firmware/components/effects/include)
add_test(NAME scene_reference_commit_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_scene_reference_commit_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Actual RuntimeControl tagged transaction host fixture, default product disabled.
target_include_directories(runtime_control_test PRIVATE ../../firmware/components/storage/include)
add_test(NAME runtime_preset_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_runtime_preset_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Portable MQTT publication ownership and exact ACK/freshness fencing.
luma_contract_test(mqtt_publication_test mqtt_publication_test.cpp)
target_include_directories(mqtt_publication_test PRIVATE ../../firmware/components/network/include)
add_test(NAME mqtt_publication_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_publication_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# App-private cold preset state publication bridge: isolated interface fixture.
luma_contract_test(mqtt_preset_publication_test ../../firmware/main/tests/mqtt_preset_publication_test.cpp)
target_include_directories(mqtt_preset_publication_test PRIVATE ../../firmware/main ../../firmware/components/network/include)
add_test(NAME mqtt_preset_publication_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_preset_publication_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Real Root/Access integration with host MQTT port; separate from original
# root mutant fixtures. Repeated baseline groups are not new test credit.
luma_contract_test(mqtt_preset_root_test ../../firmware/main/tests/runtime_root_test.cpp)
target_compile_definitions(mqtt_preset_root_test PRIVATE LUMA_MQTT_PRESET_ROOT_TEST=1)
target_include_directories(mqtt_preset_root_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/platform/include ../../firmware/components/audio_dsp/include ../../firmware/components/resources/include ../../firmware/components/render/include ../../firmware/components/domain/include ../../firmware/components/effects/include ../../firmware/components/storage/include ../../firmware/components/network/include)
target_link_libraries(mqtt_preset_root_test PRIVATE Threads::Threads)

# Exact device topic boundary and live scoped port routing.
luma_contract_test(mqtt_topics_test mqtt_topics_test.cpp)
target_include_directories(mqtt_topics_test PRIVATE ../../firmware/components/network/include)
add_test(NAME mqtt_topics_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_topics_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Same real preset publication bridge, bounded discovery wire mutations.
add_test(NAME mqtt_preset_discovery_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_preset_discovery_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Initial MQTT availability sequence over the actual publication lane.
luma_contract_test(mqtt_bootstrap_test mqtt_bootstrap_test.cpp)
target_include_directories(mqtt_bootstrap_test PRIVATE ../../firmware/components/network/include)
add_test(NAME mqtt_bootstrap_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_bootstrap_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Cold applied logical-light projection and bounded JSON (actual scene owner).
luma_contract_test(applied_light_observation_test ../../firmware/main/tests/applied_light_observation_test.cpp)
target_include_directories(applied_light_observation_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include)
add_test(NAME applied_light_observation_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_applied_light_observation_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Coherent initial applied-light/catalog observation and publication.
luma_contract_test(mqtt_coherent_startup_test ../../firmware/main/tests/mqtt_coherent_startup_test.cpp)
target_include_directories(mqtt_coherent_startup_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include)
add_test(NAME mqtt_coherent_startup_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_coherent_startup_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Typed initial light/preset discovery/state publication from the actual basic registry.
luma_contract_test(mqtt_initial_publication_test ../../firmware/main/tests/mqtt_initial_publication_test.cpp)
target_include_directories(mqtt_initial_publication_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include ../../firmware/components/effects/include ../../firmware/components/domain/include)
add_test(NAME mqtt_initial_publication_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_initial_publication_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Cold bounded MQTT light commands via common owner admission.
luma_contract_test(mqtt_light_ingress_test ../../firmware/main/tests/mqtt_light_ingress_test.cpp)
target_include_directories(mqtt_light_ingress_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include ../../firmware/components/effects/include ../../firmware/components/domain/include ../../firmware/components/resources/include)
add_test(NAME mqtt_light_ingress_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_light_ingress_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Complete fragmented light message through the existing common admission.
luma_contract_test(mqtt_light_fragments_test ../../firmware/main/tests/mqtt_light_fragments_test.cpp)
target_include_directories(mqtt_light_fragments_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include ../../firmware/components/effects/include ../../firmware/components/domain/include ../../firmware/components/resources/include)
add_test(NAME mqtt_light_fragments_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_light_fragments_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Checked MQTT preset/Manual admission through actual catalog access.
luma_contract_test(mqtt_preset_ingress_test ../../firmware/main/tests/mqtt_preset_ingress_test.cpp)
target_include_directories(mqtt_preset_ingress_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include ../../firmware/components/resources/include ../../firmware/components/storage/include)
add_test(NAME mqtt_preset_ingress_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_preset_ingress_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Initial publication and checked ingress using actual catalog and scene owners.
luma_contract_test(mqtt_catalog_startup_test ../../firmware/main/tests/mqtt_catalog_startup_test.cpp)
target_include_directories(mqtt_catalog_startup_test PRIVATE ../../firmware/main ../../firmware/components/control/include ../../firmware/components/network/include ../../firmware/components/resources/include ../../firmware/components/storage/include ../../firmware/components/effects/include ../../firmware/components/domain/include)
add_test(NAME mqtt_arrival_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_arrival_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Shared light and preset fragment owner, exercised by actual catalog startup test.
add_test(NAME mqtt_command_fragments_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_command_fragments_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

# Real Root bootstrap/checked shared fragment composition, exact negative probes.
add_test(NAME mqtt_startup_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_startup_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_refresh_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_refresh_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_state_refresh_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_state_refresh_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_cadence_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_cadence_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")
add_test(NAME mqtt_message_deadline_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_message_deadline_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_repair_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_repair_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_ack_repair_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_ack_repair_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_birth_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_birth_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_native_fragment_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_native_fragment_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

add_test(NAME mqtt_native_data_root_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_native_data_root_mutants.py"
    --root "${LUMA_ROOT}" --compiler "${CMAKE_CXX_COMPILER}")

luma_contract_test(mqtt_native_receive_test ../../firmware/main/tests/mqtt_native_receive_test.cpp)
target_include_directories(mqtt_native_receive_test PRIVATE ../../firmware/main)

luma_contract_test(mqtt_native_observation_test ../../firmware/main/tests/mqtt_native_observation_test.cpp)
target_include_directories(mqtt_native_observation_test PRIVATE ../../firmware/main)

luma_contract_test(mqtt_native_birth_failure_test ../../firmware/main/tests/mqtt_native_birth_failure_test.cpp)
target_include_directories(mqtt_native_birth_failure_test PRIVATE ../../firmware/main)

luma_contract_test(mqtt_native_callback_reentrancy_test ../../firmware/main/tests/mqtt_native_callback_reentrancy_test.cpp)
target_include_directories(mqtt_native_callback_reentrancy_test PRIVATE ../../firmware/main)
add_test(NAME mqtt_native_callback_mutants COMMAND "${Python3_EXECUTABLE}"
    "${LUMA_ROOT}/tests/unit/test_mqtt_native_callback_mutants.py" "${CMAKE_CXX_COMPILER}")

add_test(NAME qualification_toolchain_packages COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_toolchain_packages.py")

add_test(NAME qualification_native_dependencies COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_dependencies.py")

add_test(NAME qualification_run_host_qualification COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_run_host_qualification.py")

add_test(NAME qualification_evidence_batch COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_evidence_batch.py")

add_test(NAME qualification_native_direct_edges COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_direct_edges.py")

add_test(NAME qualification_native_symbols COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_symbols.py")

add_test(NAME qualification_sdk_abi_probe COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_sdk_abi_probe.py")

add_test(NAME qualification_esp_dsp_qualification COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_esp_dsp_qualification.py")

add_test(NAME qualification_libc_comparison COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_libc_comparison.py")

add_test(NAME qualification_native_image_content COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_image_content.py")

add_test(NAME qualification_native_research_batch COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_research_batch.py")

add_test(NAME qualification_native_runtime_archives COMMAND "${Python3_EXECUTABLE}" "${LUMA_ROOT}/tests/qualification/test_native_runtime_archives.py")
