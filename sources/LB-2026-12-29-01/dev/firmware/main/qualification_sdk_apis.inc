// Compile-only API compatibility against the pinned ESP-IDF SDK.
// Private native inclusion only; not a driver, runtime test or board configuration.
// All function addresses below occur in unevaluated decltype expressions.
#pragma once

#include "sdkconfig.h"
#if !defined(LUMA_QUALIFICATION_ONLY) || !defined(ESP_PLATFORM) || \
    !defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32C3)
#error "SDK driver declaration checks are native ESP32 qualification-only"
#endif

#include "soc/soc_caps.h"
#include "driver/rmt_common.h"
#include "driver/rmt_tx.h"
#include "driver/rmt_encoder.h"
#include "driver/i2s_common.h"
#include "driver/i2s_std.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace luma::app::qualification::sdk_api {

static_assert(SOC_RMT_SUPPORTED == 1 && SOC_I2S_SUPPORTED == 1);
static_assert(SOC_RMT_MEM_WORDS_PER_CHANNEL == 64);
static_assert(SOC_I2S_HW_VERSION_1 == 1);

// RMT TX driver declarations: allocation, asynchronous transmit, done,
// drain and teardown. These checks neither select nor instantiate a driver.
static_assert(std::is_same_v<decltype(&::rmt_new_tx_channel),
                             esp_err_t (*)(const rmt_tx_channel_config_t*, rmt_channel_handle_t*)>);
static_assert(std::is_same_v<decltype(&::rmt_new_simple_encoder),
                             esp_err_t (*)(const rmt_simple_encoder_config_t*, rmt_encoder_handle_t*)>);
static_assert(std::is_same_v<decltype(&::rmt_new_copy_encoder),
                             esp_err_t (*)(const rmt_copy_encoder_config_t*, rmt_encoder_handle_t*)>);
static_assert(std::is_same_v<decltype(&::rmt_transmit),
                             esp_err_t (*)(rmt_channel_handle_t, rmt_encoder_handle_t, const void*,
                                           std::size_t, const rmt_transmit_config_t*)>);
static_assert(std::is_same_v<decltype(&::rmt_tx_wait_all_done),
                             esp_err_t (*)(rmt_channel_handle_t, int)>);
static_assert(std::is_same_v<decltype(&::rmt_tx_register_event_callbacks),
                             esp_err_t (*)(rmt_channel_handle_t, const rmt_tx_event_callbacks_t*, void*)>);
static_assert(std::is_same_v<decltype(&::rmt_enable), esp_err_t (*)(rmt_channel_handle_t)>);
static_assert(std::is_same_v<decltype(&::rmt_disable), esp_err_t (*)(rmt_channel_handle_t)>);
static_assert(std::is_same_v<decltype(&::rmt_del_channel), esp_err_t (*)(rmt_channel_handle_t)>);
static_assert(std::is_same_v<decltype(&::rmt_encoder_reset), esp_err_t (*)(rmt_encoder_handle_t)>);
static_assert(std::is_same_v<decltype(&::rmt_del_encoder), esp_err_t (*)(rmt_encoder_handle_t)>);
static_assert(std::is_same_v<rmt_tx_done_callback_t,
                             bool (*)(rmt_channel_handle_t, const rmt_tx_done_event_data_t*, void*)>);
static_assert(std::is_same_v<decltype(rmt_tx_event_callbacks_t::on_trans_done), rmt_tx_done_callback_t>);
static_assert(std::is_same_v<rmt_encode_simple_cb_t,
                             std::size_t (*)(const void*, std::size_t, std::size_t, std::size_t,
                                             rmt_symbol_word_t*, bool*, void*)>);
static_assert(std::is_same_v<decltype(rmt_simple_encoder_config_t::callback), rmt_encode_simple_cb_t>);
static_assert(std::is_same_v<decltype(rmt_tx_done_event_data_t::num_symbols), std::size_t>);
static_assert(std::is_same_v<decltype(rmt_tx_channel_config_t::resolution_hz), std::uint32_t>);
static_assert(std::is_same_v<decltype(rmt_tx_channel_config_t::mem_block_symbols), std::size_t>);
static_assert(std::is_same_v<decltype(rmt_tx_channel_config_t::trans_queue_depth), std::size_t>);

// I2S standard RX declarations: allocation, initialization, read, event
// callbacks and teardown; no slot, GPIO or clock values are set.
static_assert(std::is_same_v<decltype(&::i2s_new_channel),
                             esp_err_t (*)(const i2s_chan_config_t*, i2s_chan_handle_t*, i2s_chan_handle_t*)>);
static_assert(std::is_same_v<decltype(&::i2s_channel_init_std_mode),
                             esp_err_t (*)(i2s_chan_handle_t, const i2s_std_config_t*)>);
static_assert(std::is_same_v<decltype(&::i2s_channel_get_info),
                             esp_err_t (*)(i2s_chan_handle_t, i2s_chan_info_t*)>);
static_assert(std::is_same_v<decltype(&::i2s_channel_read),
                             esp_err_t (*)(i2s_chan_handle_t, void*, std::size_t, std::size_t*, std::uint32_t)>);
static_assert(std::is_same_v<decltype(&::i2s_channel_register_event_callback),
                             esp_err_t (*)(i2s_chan_handle_t, const i2s_event_callbacks_t*, void*)>);
static_assert(std::is_same_v<decltype(&::i2s_channel_enable), esp_err_t (*)(i2s_chan_handle_t)>);
static_assert(std::is_same_v<decltype(&::i2s_channel_disable), esp_err_t (*)(i2s_chan_handle_t)>);
static_assert(std::is_same_v<decltype(&::i2s_del_channel), esp_err_t (*)(i2s_chan_handle_t)>);
static_assert(std::is_same_v<i2s_isr_callback_t, bool (*)(i2s_chan_handle_t, i2s_event_data_t*, void*)>);
static_assert(std::is_same_v<decltype(i2s_event_callbacks_t::on_recv), i2s_isr_callback_t>);
static_assert(std::is_same_v<decltype(i2s_event_callbacks_t::on_recv_q_ovf), i2s_isr_callback_t>);
static_assert(std::is_same_v<decltype(i2s_event_data_t::dma_buf), void*>);
static_assert(std::is_same_v<decltype(i2s_event_data_t::size), std::size_t>);
static_assert(std::is_same_v<decltype(i2s_chan_config_t::dma_desc_num), std::uint32_t>);
static_assert(std::is_same_v<decltype(i2s_chan_config_t::dma_frame_num), std::uint32_t>);
static_assert(std::is_same_v<decltype(i2s_std_config_t::clk_cfg), i2s_std_clk_config_t>);
static_assert(std::is_same_v<decltype(i2s_std_config_t::slot_cfg), i2s_std_slot_config_t>);
static_assert(std::is_same_v<decltype(i2s_std_config_t::gpio_cfg), i2s_std_gpio_config_t>);
static_assert(std::is_same_v<decltype(i2s_std_clk_config_t::sample_rate_hz), std::uint32_t>);
static_assert(std::is_same_v<decltype(i2s_std_slot_config_t::data_bit_width), i2s_data_bit_width_t>);
static_assert(std::is_same_v<decltype(i2s_std_slot_config_t::slot_bit_width), i2s_slot_bit_width_t>);
static_assert(std::is_same_v<decltype(i2s_std_slot_config_t::slot_mode), i2s_slot_mode_t>);
static_assert(std::is_same_v<decltype(i2s_std_slot_config_t::slot_mask), i2s_std_slot_mask_t>);
static_assert(std::is_same_v<decltype(i2s_std_slot_config_t::msb_right), bool>);

} // namespace luma::app::qualification::sdk_api
