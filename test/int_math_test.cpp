#include "fixed_containers/int_math.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>

namespace fixed_containers
{
TEST(IntMath, UnsignedIntegralAndSign)
{
    {
        static constexpr auto WRAPPED_VALUE =
            int_math::UnsignedIntegralAndSign<std::size_t>::create_positive(5);
        static_assert(WRAPPED_VALUE.is_non_negative());
        static_assert(5ULL == WRAPPED_VALUE.unsigned_value());
        static_assert(5ULL == WRAPPED_VALUE.cast<int>());
    }

    {
        static constexpr auto WRAPPED_VALUE =
            int_math::UnsignedIntegralAndSign<std::size_t>::create_negative(5);
        static_assert(WRAPPED_VALUE.is_negative());
        static_assert(5ULL == WRAPPED_VALUE.unsigned_value());
        static_assert(-5 == WRAPPED_VALUE.cast<int>());
    }
}

TEST(IntMath, Subtract)
{
    static_assert(6 == int_math::safe_subtract(15ULL, 9ULL).cast<int>());
    static_assert(-6 == int_math::safe_subtract(9ULL, 15ULL).cast<int>());
}

TEST(IntMath, Add)
{
    static_assert(24 == int_math::safe_add(15ULL, 9).cast<int>());
    static_assert(6 == int_math::safe_add(15ULL, -9).cast<int>());
    static_assert(-4 == int_math::safe_add(15ULL, -19).cast<int>());

    static_assert(6ULL == int_math::safe_add(15ULL, -9).cast<std::size_t>());
}

TEST(IntMath, DivideIntegersRoundingUpUnsigned)
{
    static_assert(0ULL == int_math::divide_integers_rounding_up(0ULL, 1ULL));
    static_assert(0ULL == int_math::divide_integers_rounding_up(0ULL, 8ULL));
    static_assert(0U == int_math::divide_integers_rounding_up(0U, 8U));
    static_assert(1ULL == int_math::divide_integers_rounding_up(1ULL, 8ULL));
    static_assert(1ULL == int_math::divide_integers_rounding_up(7ULL, 8ULL));
    static_assert(1ULL == int_math::divide_integers_rounding_up(8ULL, 8ULL));
    static_assert(2ULL == int_math::divide_integers_rounding_up(9ULL, 8ULL));
    static_assert(2ULL == int_math::divide_integers_rounding_up(16ULL, 8ULL));
    static_assert(3ULL == int_math::divide_integers_rounding_up(17ULL, 8ULL));

    constexpr std::uint64_t MAX_U64 = (std::numeric_limits<std::uint64_t>::max)();
    static_assert(std::uint64_t{0} ==
                  int_math::divide_integers_rounding_up(std::uint64_t{0}, MAX_U64));
    static_assert(MAX_U64 == int_math::divide_integers_rounding_up(MAX_U64, std::uint64_t{1}));
    static_assert((std::uint64_t{1} << 63U) ==
                  int_math::divide_integers_rounding_up(MAX_U64, std::uint64_t{2}));
    static_assert(std::uint64_t{1} == int_math::divide_integers_rounding_up(MAX_U64, MAX_U64));
    static_assert(std::uint64_t{1} ==
                  int_math::divide_integers_rounding_up(MAX_U64 - std::uint64_t{1}, MAX_U64));

    for (std::uint32_t dividend = 0; dividend <= 255; ++dividend)
    {
        for (std::uint32_t divisor = 1; divisor <= 255; ++divisor)
        {
            const std::uint8_t result = int_math::divide_integers_rounding_up(
                static_cast<std::uint8_t>(dividend), static_cast<std::uint8_t>(divisor));
            const auto quotient = static_cast<std::int64_t>(result);
            const auto num = static_cast<std::int64_t>(dividend);
            const auto den = static_cast<std::int64_t>(divisor);
            ASSERT_LT((quotient - 1) * den, num);
            ASSERT_LE(num, quotient * den);
        }
    }
}

TEST(IntMath, DivideIntegersRoundingUpSigned)
{
    static_assert(0 == int_math::divide_integers_rounding_up(0, 1));
    static_assert(0 == int_math::divide_integers_rounding_up(0, 8));
    static_assert(0 == int_math::divide_integers_rounding_up(0, -8));
    static_assert(1 == int_math::divide_integers_rounding_up(1, 8));
    static_assert(1 == int_math::divide_integers_rounding_up(8, 8));
    static_assert(2 == int_math::divide_integers_rounding_up(9, 8));

    static_assert(0 == int_math::divide_integers_rounding_up(-1, 8));
    static_assert(-2 == int_math::divide_integers_rounding_up(-7, 3));
    static_assert(-2 == int_math::divide_integers_rounding_up(-6, 3));
    static_assert(-1 == int_math::divide_integers_rounding_up(-8, 8));
    static_assert(-1 == int_math::divide_integers_rounding_up(-9, 8));

    static_assert(0 == int_math::divide_integers_rounding_up(1, -8));
    static_assert(-2 == int_math::divide_integers_rounding_up(7, -3));
    static_assert(-2 == int_math::divide_integers_rounding_up(6, -3));

    static_assert(1 == int_math::divide_integers_rounding_up(-1, -8));
    static_assert(3 == int_math::divide_integers_rounding_up(-7, -3));
    static_assert(2 == int_math::divide_integers_rounding_up(-6, -3));

    constexpr int MAX_I32 = (std::numeric_limits<int>::max)();
    constexpr int MIN_I32 = (std::numeric_limits<int>::min)();
    static_assert(0 == int_math::divide_integers_rounding_up(0, MAX_I32));
    static_assert(0 == int_math::divide_integers_rounding_up(0, MIN_I32));
    static_assert(MAX_I32 == int_math::divide_integers_rounding_up(MAX_I32, 1));
    static_assert((MAX_I32 / 2) + 1 == int_math::divide_integers_rounding_up(MAX_I32, 2));
    static_assert(1 == int_math::divide_integers_rounding_up(MAX_I32, MAX_I32));
    static_assert(MIN_I32 == int_math::divide_integers_rounding_up(MIN_I32, 1));
    static_assert(MIN_I32 / 2 == int_math::divide_integers_rounding_up(MIN_I32, 2));
    static_assert(MIN_I32 / 3 == int_math::divide_integers_rounding_up(MIN_I32, 3));
    static_assert(-(MIN_I32 / 2) == int_math::divide_integers_rounding_up(MIN_I32, -2));
    static_assert((MIN_I32 / -3) + 1 == int_math::divide_integers_rounding_up(MIN_I32, -3));
    static_assert(1 == int_math::divide_integers_rounding_up(MIN_I32, MIN_I32));

    constexpr std::int16_t MAX_I16 = (std::numeric_limits<std::int16_t>::max)();
    constexpr std::int16_t MIN_I16 = (std::numeric_limits<std::int16_t>::min)();
    static_assert(MAX_I16 == int_math::divide_integers_rounding_up(MAX_I16, std::int16_t{1}));
    static_assert(static_cast<std::int16_t>((MAX_I16 / 2) + 1) ==
                  int_math::divide_integers_rounding_up(MAX_I16, std::int16_t{2}));
    static_assert(MIN_I16 == int_math::divide_integers_rounding_up(MIN_I16, std::int16_t{1}));
    static_assert(static_cast<std::int16_t>(MIN_I16 / 2) ==
                  int_math::divide_integers_rounding_up(MIN_I16, std::int16_t{2}));

    for (int dividend = -128; dividend <= 127; ++dividend)
    {
        for (int divisor = -128; divisor <= 127; ++divisor)
        {
            if (divisor == 0)
            {
                continue;
            }
            const std::int16_t result = int_math::divide_integers_rounding_up(
                static_cast<std::int16_t>(dividend), static_cast<std::int16_t>(divisor));
            const auto quotient = static_cast<std::int64_t>(result);
            const auto num = static_cast<std::int64_t>(dividend);
            const auto den = static_cast<std::int64_t>(divisor);
            if (den > 0)
            {
                ASSERT_LT((quotient - 1) * den, num);
                ASSERT_LE(num, quotient * den);
            }
            else
            {
                ASSERT_LE(quotient * den, num);
                ASSERT_LT(num, (quotient - 1) * den);
            }
        }
    }
}

TEST(IntMath, DivideIntegersRoundingUpDeath)
{
    EXPECT_DEATH((void)int_math::divide_integers_rounding_up(0ULL, 0ULL), "");
    EXPECT_DEATH((void)int_math::divide_integers_rounding_up(1, 0), "");
    EXPECT_DEATH((void)int_math::divide_integers_rounding_up((std::numeric_limits<int>::min)(), -1),
                 "");
}

}  // namespace fixed_containers
