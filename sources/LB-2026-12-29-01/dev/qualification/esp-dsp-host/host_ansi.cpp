// Host research only: no ESP32 execution, product backend or flash permission.
#include "dsps_fft2r.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

static_assert(__cplusplus == 202002L);
static_assert(std::endian::native == std::endian::little);
static_assert(sizeof(int) == 4 && sizeof(std::int16_t) == 2);
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(__cpp_rtti) || defined(__GXX_RTTI)
#error "Research harness requires C++20 without exceptions or RTTI"
#endif
#if defined(ESP_PLATFORM) || defined(__XTENSA__) || defined(__riscv)
#error "Host ANSI only"
#endif

namespace {
constexpr int N = 512;
constexpr int max_input = 8192; // bounded component envelope; NOT full Q15
constexpr long double tolerance = 24.0L; // research-only, predeclared per-component LSB
constexpr long double pi = 3.141592653589793238462643383279502884L;
constexpr std::uint64_t guard = 0x5abc21d6e49f3078ULL;
std::size_t memalign_calls = 0, free_calls = 0, allocation_size = 0, alignment = 0;
void* allocated = nullptr;
bool freed_expected = false;

[[noreturn]] void fail(const char* what) {
    std::fprintf(stderr, "host ANSI research failed: %s\n", what);
    std::exit(1);
}
void require(bool ok, const char* what) { if (!ok) fail(what); }

template <std::size_t Size> struct alignas(16) Buffer {
    std::array<std::uint64_t, 2> pre{guard, guard};
    alignas(16) std::array<std::int16_t, Size> values{};
    std::array<std::uint64_t, 2> post{guard, guard};
    void check() const {
        require(pre[0] == guard && pre[1] == guard && post[0] == guard && post[1] == guard,
                "buffer canary");
        require(reinterpret_cast<std::uintptr_t>(values.data()) % 16 == 0, "buffer alignment");
    }
};
using Data = Buffer<2 * N>;
using Table = Buffer<N>;
using Samples = std::array<std::int16_t, 2 * N>;
static_assert(sizeof(Data::values) == 2048 && sizeof(Table::values) == 1024);

unsigned reverse9(unsigned x) {
    unsigned r = 0;
    for (int i = 0; i < 9; ++i) { r = 2 * r + (x & 1U); x >>= 1; }
    return r;
}
std::int16_t rounded(long double x) {
    const auto v = std::llround(x);
    require(v >= -max_input && v <= max_input, "input envelope");
    return static_cast<std::int16_t>(v);
}
std::uint32_t next(std::uint32_t& s) {
    s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s;
}
constexpr std::array<const char*, 10> names{
    "zero", "dc_complex", "impulse_origin", "impulse_shifted", "bin_complex",
    "bin_real", "off_bin", "alternating", "low_level", "seeded_complex"};
Samples make(unsigned id) {
    Samples x{};
    std::uint32_t rng = 0x31c29badU;
    for (int j = 0; j < N; ++j) {
        auto& re = x[2*j]; auto& im = x[2*j+1];
        const long double t = 2*pi*j/N;
        switch (id) {
        case 0: break;
        case 1: re = 4096; im = -2048; break;
        case 2: if (j == 0) { re = 8192; im = -4096; } break;
        case 3: if (j == 137) { re = -8192; im = 8192; } break;
        case 4: re = rounded(7000*std::cos(31*t)); im = rounded(7000*std::sin(31*t)); break;
        case 5: re = rounded(8192*std::cos(83*t)); break;
        case 6: re = rounded(6800*std::cos(19.25L*t)); im = rounded(5000*std::sin(19.25L*t)); break;
        case 7: re = (j & 1) ? -8192 : 8192; im = (j & 1) ? 4096 : -4096; break;
        case 8: re = rounded(7*std::cos(57*t)); im = rounded(3*std::sin(57*t)); break;
        case 9: re = static_cast<std::int16_t>(static_cast<int>(next(rng)%16385U)-8192);
                im = static_cast<std::int16_t>(static_cast<int>(next(rng)%16385U)-8192); break;
        default: fail("unknown vector");
        }
        require(std::abs(static_cast<int>(re)) <= max_input &&
                std::abs(static_cast<int>(im)) <= max_input, "input amplitude");
    }
    return x;
}

// Independent direct DFT, not another FFT implementation. Natural order,
// forward sign and 1/N normalization; expected bounded quantization error.
long double compare(const Samples& input, const Samples& actual) {
    long double worst = 0;
    for (int k = 0; k < N; ++k) {
        long double re = 0, im = 0;
        for (int j = 0; j < N; ++j) {
            const long double a = -2*pi*static_cast<long double>(k*j % N)/N;
            const auto c = std::cos(a), s = std::sin(a);
            re += input[2*j]*c - input[2*j+1]*s;
            im += input[2*j]*s + input[2*j+1]*c;
        }
        const auto er = std::abs(re/N - actual[2*k]), ei = std::abs(im/N - actual[2*k+1]);
        if (er > worst) worst = er;
        if (ei > worst) worst = ei;
    }
    require(worst <= tolerance, "direct DFT/N research tolerance");
    return worst;
}
std::uint64_t checksum(const Samples& a) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto v : a) {
        const auto u = static_cast<std::uint16_t>(v);
        hash = (hash ^ (u & 255U)) * 1099511628211ULL;
        hash = (hash ^ (u >> 8)) * 1099511628211ULL;
    }
    return hash;
}
Samples transform(const Samples& input, Table& table) {
    Data b; b.values = input;
    require(dsps_fft2r_sc16_ansi_(b.values.data(), N, table.values.data()) == ESP_OK, "ANSI transform");
    b.check(); table.check();
    const auto scrambled = b.values;
    require(dsps_bit_rev_sc16_ansi(b.values.data(), N) == ESP_OK, "bit reversal");
    b.check(); table.check();
    for (unsigned i = 0; i < N; ++i) {
        const auto rev = reverse9(i);
        require(b.values[2*i] == scrambled[2*rev] && b.values[2*i+1] == scrambled[2*rev+1],
                "independent bit reversal");
    }
    return b.values;
}
}

// GNU linker wrapping observes calls made by linked objects; not a general
// libc/OS heap trace and not a native ESP32 allocator observation.
extern "C" void* __real_memalign(std::size_t, std::size_t);
extern "C" void __real_free(void*);
extern "C" void* __wrap_memalign(std::size_t a, std::size_t n) {
    ++memalign_calls; alignment = a; allocation_size = n;
    allocated = __real_memalign(a, n);
    if (!allocated) fail("host allocation unavailable");
    return allocated;
}
extern "C" void __wrap_free(void* x) {
    ++free_calls; freed_expected = x == allocated;
    __real_free(x);
}

int main() {
    Table table, second;
    Data data;
    require(dsps_fft2r_sc16_initialized == 0, "initial vendor state");
    require(dsps_fft2r_sc16_ansi_(data.values.data(), N, table.values.data()) ==
            ESP_ERR_DSP_UNINITIALIZED, "uninitialized transform");
    require(dsps_fft2r_sc16_ansi_(data.values.data(), N-1, table.values.data()) ==
            ESP_ERR_DSP_INVALID_LENGTH, "non-power-of-two transform");
    require(dsps_bit_rev_sc16_ansi(data.values.data(), N-1) == ESP_ERR_DSP_INVALID_LENGTH, "invalid bit reversal");
    require(dsps_gen_w_r2_sc16(table.values.data(), N-1) == ESP_ERR_DSP_INVALID_LENGTH, "invalid table generate");
    require(dsps_fft2r_init_sc16(table.values.data(), N+1) == ESP_ERR_DSP_PARAM_OUTOFRANGE, "size cap");
    require(dsps_fft2r_init_sc16(table.values.data(), 0) == ESP_OK &&
            dsps_fft2r_sc16_initialized == 0, "zero init observation");
    require(dsps_fft2r_init_sc16(table.values.data(), N) == ESP_OK, "caller init");
    require(dsps_fft2r_sc16_initialized == 1 && dsps_fft_w_table_sc16 == table.values.data() &&
            dsps_fft_w_table_sc16_size == N, "caller-owned globals");
    const auto twiddle = table.values;
    require(dsps_fft2r_init_sc16(second.values.data(), N) == ESP_OK &&
            dsps_fft_w_table_sc16 == table.values.data() && second.values == Table{}.values,
            "repeated init retains original caller table");
    require(table.values == twiddle, "repeat init table");
    require(memalign_calls == 0 && free_calls == 0, "caller initialization allocations");
    table.check(); second.check(); data.check();
    std::printf("{\"schema\":1,\"n\":512,\"max_input_component\":8192,"
                "\"tolerance_lsb\":24,\"vectors\":[");
    for (unsigned id = 0; id < names.size(); ++id) {
        const auto input = make(id);
        const auto first = transform(input, table);
        const auto repeated = transform(input, table);
        require(first == repeated, "exact repeat");
        const auto error = compare(input, first);
        require(table.values == twiddle, "FFT table mutation");
        std::printf("%s{\"name\":\"%s\",\"max_error_lsb\":%.12Lf,"
                    "\"output_fnv1a64\":\"%016llx\",\"repeat_equal\":true}",
                    id ? "," : "", names[id], error,
                    static_cast<unsigned long long>(checksum(first)));
    }
    require(memalign_calls == 0 && free_calls == 0, "caller transforms allocations");
    dsps_fft2r_deinit_sc16();
    require(dsps_fft2r_sc16_initialized == 0 && memalign_calls == 0 && free_calls == 0,
            "caller deinit no free");
    require(dsps_fft_w_table_sc16 == table.values.data() && dsps_fft_w_table_sc16_size == N,
            "caller deinit leaves pointer and size (observation only)");
    require(dsps_fft2r_init_sc16(nullptr, N) == ESP_OK && dsps_fft2r_sc16_initialized == 1,
            "vendor-owned init");
    require(memalign_calls == 1 && free_calls == 0 && allocation_size == N*sizeof(std::int16_t) &&
            alignment == 16 && dsps_fft_w_table_sc16 == allocated &&
            reinterpret_cast<std::uintptr_t>(allocated)%16 == 0, "vendor-owned allocation");
    dsps_fft2r_deinit_sc16();
    require(dsps_fft2r_sc16_initialized == 0 && memalign_calls == 1 && free_calls == 1 && freed_expected,
            "vendor-owned free");
    dsps_fft2r_deinit_sc16();
    require(free_calls == 1, "repeat deinit");
    table.check(); second.check(); data.check();
    std::printf("],\"caller_owned\":{\"memalign_calls\":0,\"free_calls\":0,"
                "\"repeat_init_retains_table\":true,\"deinit_retains_pointer_and_size\":true},"
                "\"vendor_owned\":{\"memalign_calls\":1,\"free_calls\":1,"
                "\"allocated_bytes\":1024,\"alignment\":16},"
                "\"invalid_length_and_uninitialized\":true,\"canaries\":true,"
                "\"independent_bit_reversal\":true,\"status\":\"PASS\"}\n");
}
