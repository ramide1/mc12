#include "mc125/rng/java_random.h"

#include <cmath>

namespace mc125::rng {

void java_random::set_seed(std::int64_t seed) noexcept {
    seed_ = (static_cast<std::uint64_t>(seed) ^ multiplier_) & mask_;
    have_next_next_gaussian_ = false;
}

std::int32_t java_random::next(std::int32_t bits) noexcept {
    seed_ = (seed_ * multiplier_ + addend_) & mask_;
    return static_cast<std::int32_t>(seed_ >> static_cast<unsigned>(48 - bits));
}

std::int32_t java_random::next_int() noexcept {
    return next(32);
}

std::int32_t java_random::next_int(std::int32_t bound) noexcept {
    if (bound <= 0) {
        return 0;
    }
    if ((bound & -bound) == bound) {
        // bound is a power of 2
        const auto raw = static_cast<std::int64_t>(next(31));
        return static_cast<std::int32_t>((static_cast<std::int64_t>(bound) * raw) >> 31U);
    }
    std::int32_t bits{0};
    std::int32_t val{0};
    do {
        bits = next(31);
        val = bits % bound;
    } while (bits - val + (bound - 1) < 0);
    return val;
}

std::int64_t java_random::next_long() noexcept {
    const auto hi = static_cast<std::int64_t>(next(32));
    const auto lo = static_cast<std::int64_t>(next(32));
    return (hi << 32U) + lo;
}

bool java_random::next_boolean() noexcept {
    return next(1) != 0;
}

float java_random::next_float() noexcept {
    constexpr float scale = 1.0F / static_cast<float>(1U << 24U);
    return static_cast<float>(next(24)) * scale;
}

double java_random::next_double() noexcept {
    const auto hi = static_cast<std::int64_t>(next(26)) << 27U;
    const auto lo = static_cast<std::int64_t>(next(27));
    constexpr double scale = 1.0 / static_cast<double>(1ULL << 53U);
    return static_cast<double>(hi + lo) * scale;
}

double java_random::next_gaussian() noexcept {
    if (have_next_next_gaussian_) {
        have_next_next_gaussian_ = false;
        return next_next_gaussian_;
    }
    double v1{0.0};
    double v2{0.0};
    double s{0.0};
    do {
        v1 = 2.0 * next_double() - 1.0;
        v2 = 2.0 * next_double() - 1.0;
        s = v1 * v1 + v2 * v2;
    } while (s >= 1.0 || s == 0.0);
    const double multiplier = std::sqrt(-2.0 * std::log(s) / s);
    next_next_gaussian_ = v2 * multiplier;
    have_next_next_gaussian_ = true;
    return v1 * multiplier;
}

}  // namespace mc125::rng
