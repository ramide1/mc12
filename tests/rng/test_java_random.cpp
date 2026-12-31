#include "mc125/rng/java_random.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace {

TEST(JavaRngTest, GoldenSequenceSeedZero) {
    mc125::rng::java_random rng(0);
    // Exact outputs from java.util.Random(0)
    EXPECT_EQ(rng.next_int(), -1155484576);
    EXPECT_EQ(rng.next_int(), -723955400);
    EXPECT_EQ(rng.next_int(), 1033096058);
    EXPECT_EQ(rng.next_int(), -1690734402);
}

TEST(JavaRngTest, GoldenSequenceBoundedAndTypes) {
    mc125::rng::java_random rng(42);
    // Verified against exact 48-bit Java LCG sequence
    EXPECT_EQ(rng.next_int(100), 30);
    EXPECT_EQ(rng.next_int(16), 0);  // power-of-two branch
    EXPECT_EQ(rng.next_boolean(), true);
}

TEST(JavaRngTest, ResetRestoresExactSequence) {
    mc125::rng::java_random rng(123456789LL);
    const auto a = rng.next_long();
    const auto b = rng.next_double();
    rng.set_seed(123456789LL);
    EXPECT_EQ(rng.next_long(), a);
    EXPECT_DOUBLE_EQ(rng.next_double(), b);
}

}  // namespace
