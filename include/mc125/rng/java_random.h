#pragma once

#include <cstdint>

namespace mc125::rng {

// Exact clean-room implementation of Java's java.util.Random 48-bit LCG.
class java_random {
public:
    explicit java_random(std::int64_t seed) noexcept { set_seed(seed); }

    void set_seed(std::int64_t seed) noexcept;
    [[nodiscard]] std::int32_t next_int() noexcept;
    [[nodiscard]] std::int32_t next_int(std::int32_t bound) noexcept;
    [[nodiscard]] std::int64_t next_long() noexcept;
    [[nodiscard]] bool next_boolean() noexcept;
    [[nodiscard]] float next_float() noexcept;
    [[nodiscard]] double next_double() noexcept;
    [[nodiscard]] double next_gaussian() noexcept;

private:
    [[nodiscard]] std::int32_t next(std::int32_t bits) noexcept;

    static constexpr std::uint64_t multiplier_ = 0x5DEECE66DULL;
    static constexpr std::uint64_t addend_ = 0xBULL;
    static constexpr std::uint64_t mask_ = (1ULL << 48U) - 1ULL;

    std::uint64_t seed_{0};
    double next_next_gaussian_{0.0};
    bool have_next_next_gaussian_{false};
};

}  // namespace mc125::rng
