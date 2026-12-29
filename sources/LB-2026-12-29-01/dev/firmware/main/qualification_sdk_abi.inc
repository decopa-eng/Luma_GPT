// Compile-only ESP32 Picolibc/public C ABI observation. Native private include.
// No library call, allocation, device operation or private libc structure access.
// The immutable observation is emitted into the qualification_main object, not
// required to survive final ELF section collection. No runtime test is implied.
#pragma once

#include "sdkconfig.h"
#if !defined(LUMA_QUALIFICATION_ONLY) || !defined(ESP_PLATFORM) || \
    !defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32C3) || \
    !defined(__XTENSA__)
#error "ABI probe is native ESP32 qualification-only"
#endif
#if !defined(CONFIG_LIBC_PICOLIBC) || CONFIG_LIBC_PICOLIBC != 1 || \
    (defined(CONFIG_LIBC_NEWLIB) && CONFIG_LIBC_NEWLIB != 0)
#error "ABI probe requires resolved Picolibc configuration"
#endif

#include <picolibc.h>
#include <bit>
#include <cerrno>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/types.h>
#include <type_traits>
#include <utility>

#if !defined(__PICOLIBC__) || !defined(__PICOLIBC_MINOR__) || \
    !defined(__PICOLIBC_PATCHLEVEL__) || !defined(__PICOLIBC_VERSION__)
#error "ABI probe requires actual Picolibc toolchain headers"
#endif

namespace luma::app::qualification::sdk_abi {

// The pinned SDK compiler package selects Espressif Picolibc 1.8.10.
// A private Newlib _reent layout or binary compatibility is NOT assumed.
static_assert(__PICOLIBC__ == 1 && __PICOLIBC_MINOR__ == 8 &&
              __PICOLIBC_PATCHLEVEL__ == 10);
static_assert(CHAR_BIT == 8 && std::endian::native == std::endian::little);
static_assert(sizeof(char) == 1 && sizeof(short) == 2 && sizeof(int) == 4 &&
              sizeof(long) == 4 && sizeof(long long) == 8 && sizeof(void*) == 4);
static_assert(sizeof(std::size_t) == 4 && sizeof(std::ptrdiff_t) == 4 &&
              sizeof(std::intptr_t) == 4 && sizeof(std::uintptr_t) == 4);
static_assert(sizeof(std::uint8_t) == 1 && sizeof(std::uint16_t) == 2 &&
              sizeof(std::uint32_t) == 4 && sizeof(std::uint64_t) == 8);
static_assert(sizeof(float) == 4 && sizeof(double) == 8);
static_assert(std::is_standard_layout_v<::timespec>);

// These are only public declaration/return-type checks. All call and variable
// expressions below are unevaluated operands; no external relocation or call
// is needed for them. In particular, never read errno or the stream objects.
static_assert(std::is_same_v<decltype((errno)), int&>);
static_assert(std::is_same_v<std::remove_cv_t<std::remove_reference_t<decltype((stdin))>>, std::FILE*>);
static_assert(std::is_same_v<std::remove_cv_t<std::remove_reference_t<decltype((stdout))>>, std::FILE*>);
static_assert(std::is_same_v<std::remove_cv_t<std::remove_reference_t<decltype((stderr))>>, std::FILE*>);
static_assert(std::is_same_v<decltype(::malloc(std::declval<std::size_t>())), void*>);
static_assert(std::is_same_v<decltype(::free(std::declval<void*>())), void>);
static_assert(std::is_same_v<decltype(::realloc(std::declval<void*>(), std::declval<std::size_t>())), void*>);
static_assert(std::is_same_v<decltype(::memcpy(std::declval<void*>(), std::declval<const void*>(),
                                                std::declval<std::size_t>())), void*>);
static_assert(std::is_same_v<decltype(::memmove(std::declval<void*>(), std::declval<const void*>(),
                                                 std::declval<std::size_t>())), void*>);
static_assert(std::is_same_v<decltype(::fread(std::declval<void*>(), std::declval<std::size_t>(),
                                               std::declval<std::size_t>(), std::declval<std::FILE*>())), std::size_t>);
static_assert(std::is_same_v<decltype(::fwrite(std::declval<const void*>(), std::declval<std::size_t>(),
                                                std::declval<std::size_t>(), std::declval<std::FILE*>())), std::size_t>);
static_assert(std::is_same_v<decltype(::fflush(std::declval<std::FILE*>())), int>);
static_assert(std::is_same_v<decltype(::snprintf(std::declval<char*>(), std::declval<std::size_t>(),
                                                  "%s", std::declval<const char*>())), int>);
static_assert(std::is_same_v<decltype(::time(std::declval<std::time_t*>())), std::time_t>);

#if defined(CONFIG_LIBC_PICOLIBC_NEWLIB_COMPATIBILITY) && CONFIG_LIBC_PICOLIBC_NEWLIB_COMPATIBILITY
constexpr std::uint32_t newlib_compat = 1;
#else
constexpr std::uint32_t newlib_compat = 0;
#endif

// Fixed schema 1: 40 consecutive little-endian uint32_t words (160 bytes).
// Numeric magic 0x4c414249, not an ASCII byte string; target 1 = ESP32.
// Observation-only fields (layout/alignments/time etc.) are not release gates.
// Do not compare the observed layout with an unbuilt alternate Newlib profile.
[[gnu::used, gnu::section(".rodata.luma_qualification_abi"), gnu::aligned(4)]]
static constexpr std::uint32_t abi_words[] = {
    0x4c414249U, // magic
    1U, // schema
    40U, // words
    1U, // target
    __PICOLIBC__, // picolibc_major
    __PICOLIBC_MINOR__, // picolibc_minor
    __PICOLIBC_PATCHLEVEL__, // picolibc_patch
    CONFIG_LIBC_PICOLIBC, // config_picolibc
    newlib_compat, // config_newlib_compat
    1U, // little_endian
    CHAR_BIT, // char_bit
    sizeof(char), // sizeof_char
    sizeof(short), // sizeof_short
    sizeof(int), // sizeof_int
    sizeof(long), // sizeof_long
    sizeof(long long), // sizeof_long_long
    sizeof(void*), // sizeof_void_ptr
    sizeof(std::size_t), // sizeof_size_t
    sizeof(std::ptrdiff_t), // sizeof_ptrdiff_t
    sizeof(std::intptr_t), // sizeof_intptr_t
    sizeof(std::uintptr_t), // sizeof_uintptr_t
    sizeof(float), // sizeof_float
    sizeof(double), // sizeof_double
    sizeof(long double), // sizeof_long_double
    alignof(void*), // alignof_void_ptr
    alignof(std::uint64_t), // alignof_uint64_t
    alignof(std::max_align_t), // alignof_max_align_t
    sizeof(std::time_t), // sizeof_time_t
    std::is_signed_v<std::time_t> ? 1U : 0U, // time_t_signed
    sizeof(std::clock_t), // sizeof_clock_t
    sizeof(::off_t), // sizeof_off_t
    std::is_signed_v<::off_t> ? 1U : 0U, // off_t_signed
    sizeof(std::fpos_t), // sizeof_fpos_t
    sizeof(std::FILE*), // sizeof_FILE_ptr
    sizeof(::timespec), // sizeof_timespec
    alignof(::timespec), // alignof_timespec
    offsetof(::timespec, tv_sec), // offsetof_timespec_sec
    offsetof(::timespec, tv_nsec), // offsetof_timespec_nsec
    sizeof(decltype(::timespec::tv_sec)), // sizeof_timespec_sec
    sizeof(decltype(::timespec::tv_nsec)), // sizeof_timespec_nsec
};
static_assert(sizeof(abi_words) == 160 && sizeof(abi_words) / sizeof(abi_words[0]) == 40);

} // namespace luma::app::qualification::sdk_abi
