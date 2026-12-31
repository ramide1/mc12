#include "mc125/core/binary_io.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <vector>

namespace {

using mc125::core::binary_reader;
using mc125::core::binary_writer;

TEST(CoreIoTest, PrimitivesBigEndianRoundTrip) {
    binary_writer w;
    w.write_u8(0xABU);
    w.write_i8(-42);
    w.write_bool(true);
    w.write_bool(false);
    w.write_u16_be(0x1234U);
    w.write_i16_be(-12345);
    w.write_i32_be(0x01020304);
    w.write_i64_be(0x0102030405060708LL);
    w.write_f32_be(3.25F);
    w.write_f64_be(-12345.6789);

    binary_reader r(w.data());
    EXPECT_EQ(r.read_u8(), 0xABU);
    EXPECT_EQ(r.read_i8(), -42);
    EXPECT_EQ(r.read_bool(), true);
    EXPECT_EQ(r.read_bool(), false);
    EXPECT_EQ(r.read_u16_be(), 0x1234U);
    EXPECT_EQ(r.read_i16_be(), -12345);
    EXPECT_EQ(r.read_i32_be(), 0x01020304);
    EXPECT_EQ(r.read_i64_be(), 0x0102030405060708LL);
    EXPECT_FLOAT_EQ(r.read_f32_be().value(), 3.25F);
    EXPECT_DOUBLE_EQ(r.read_f64_be().value(), -12345.6789);
    EXPECT_TRUE(r.at_end());
}

TEST(CoreIoTest, BigEndianByteOrderGoldenVector) {
    binary_writer w;
    w.write_i32_be(0x12345678);
    const std::vector<std::uint8_t> expected{0x12U, 0x34U, 0x56U, 0x78U};
    EXPECT_EQ(w.data(), expected);
}

TEST(CoreIoTest, ModifiedUtf8HandlesEmbeddedNull) {
    binary_writer w;
    const std::string with_null("A\0B", 3);
    ASSERT_TRUE(w.write_modified_utf8(with_null));
    const std::vector<std::uint8_t> expected{0x00U, 0x04U, 'A', 0xC0U, 0x80U, 'B'};
    EXPECT_EQ(w.data(), expected);

    binary_reader r(w.data());
    const auto decoded = r.read_modified_utf8();
    ASSERT_TRUE(decoded.has_value());
    EXPECT_EQ(*decoded, with_null);
}

TEST(CoreIoTest, JavaUtf16BeGoldenVectorAndSurrogatePair) {
    binary_writer w;
    ASSERT_TRUE(w.write_java_utf16be("Hi§"));
    // "Hi§" -> length 3, 'H'=0048, 'i'=0069, '§'=00A7
    const std::vector<std::uint8_t> expected{
        0x00U, 0x03U, 0x00U, 0x48U, 0x00U, 0x69U, 0x00U, 0xA7U};
    EXPECT_EQ(w.data(), expected);

    binary_reader r(w.data());
    EXPECT_EQ(r.read_java_utf16be(), std::string("Hi§"));

    // Surrogate pair test: U+1F600 (😀)
    binary_writer w2;
    const std::string emoji("\xF0\x9F\x98\x80");
    ASSERT_TRUE(w2.write_java_utf16be(emoji));
    binary_reader r2(w2.data());
    EXPECT_EQ(r2.read_java_utf16be(), emoji);
}

TEST(CoreIoTest, RejectsTruncatedAndNegativeLength) {
    const std::vector<std::uint8_t> truncated{0x00U, 0x05U, 0x00U, 'A'};
    binary_reader r(truncated);
    EXPECT_FALSE(r.read_java_utf16be().has_value());

    const std::vector<std::uint8_t> neg_len{0xFFU, 0xFFU};
    binary_reader r2(neg_len);
    EXPECT_FALSE(r2.read_java_utf16be().has_value());

    const std::vector<std::uint8_t> short_i32{0x01U, 0x02U};
    binary_reader r3(short_i32);
    EXPECT_FALSE(r3.read_i32_be().has_value());
    EXPECT_EQ(r3.remaining(), 2U);
}

}  // namespace
