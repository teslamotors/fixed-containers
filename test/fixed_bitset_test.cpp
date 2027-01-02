#include "fixed_containers/fixed_bitset.hpp"

#include "test_utilities_common.hpp"

#include "fixed_containers/concepts.hpp"
#include "fixed_containers/sequence_container_checking.hpp"
#include "fixed_containers/source_location.hpp"
#include "fixed_containers/string_literal.hpp"

#include <gtest/gtest.h>

#include <bitset>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <limits>
#include <string>
#include <type_traits>

namespace fixed_containers
{

using FixedBitsetType = FixedBitset<5>;
static_assert(TriviallyCopyable<FixedBitsetType>);
static_assert(NotTrivial<FixedBitsetType>);
static_assert(StandardLayout<FixedBitsetType>);
static_assert(IsStructuralType<FixedBitsetType>);
static_assert(sizeof(FixedBitset<32>) == 4);
static_assert(sizeof(FixedBitset<33>) == 8);
static_assert(sizeof(FixedBitset<64>) == 8);
static_assert(sizeof(FixedBitset<65>) == 16);

TEST(FixedBitset, DefaultConstructor)
{
    constexpr FixedBitset<8> VAL1{};
    static_assert(8 == VAL1.size());
    static_assert(0 == VAL1.count());
}

TEST(FixedBitset, UnsignedLongLongConstructor)
{
    {
        constexpr FixedBitset<8> VAL1{42};  // [0,0,1,0,1,0,1,0]
        static_assert(8 == VAL1.size());
        static_assert(3 == VAL1.count());
    }

    {
        constexpr FixedBitset<8> VAL1{0xfff0};  // [1,1,1,1,0,0,0,0]
        static_assert(8 == VAL1.size());
        static_assert(4 == VAL1.count());
    }

    {
        constexpr FixedBitset<0> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(0 == VAL1.size());
        static_assert(0 == VAL1.count());
        static_assert(!VAL1.any());
        static_assert(VAL1.none());
        static_assert(VAL1.all());
        static_assert(VAL1 == FixedBitset<0>{});
        static_assert(0U == VAL1.to_ulong());
        static_assert(0ULL == VAL1.to_ullong());
    }

    {
        constexpr FixedBitset<32> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(32 == VAL1.size());
        static_assert(32 == VAL1.count());
        static_assert(VAL1.all());
        static_assert(0xFFFFFFFFU == VAL1.to_ulong());
        static_assert(0xFFFFFFFFULL == VAL1.to_ullong());

        constexpr FixedBitset<32> VAL2{1ULL << 32U};
        static_assert(0 == VAL2.count());
        static_assert(!VAL2.any());
        static_assert(VAL2.none());
        static_assert(VAL2 == FixedBitset<32>{});
    }

    {
        constexpr FixedBitset<33> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(33 == VAL1.size());
        static_assert(33 == VAL1.count());
        static_assert(VAL1.all());
        static_assert(((1ULL << 33U) - 1ULL) == VAL1.to_ullong());

        constexpr FixedBitset<33> VAL2{1ULL << 33U};
        static_assert(0 == VAL2.count());
        static_assert(!VAL2.any());
        static_assert(VAL2.none());
        static_assert(VAL2 == FixedBitset<33>{});
    }

    {
        constexpr FixedBitset<40> VAL1{0xFFFFFFFFFFFFFFFFULL};
        constexpr FixedBitset<40> ALL_SET = []
        {
            FixedBitset<40> bitset{};
            bitset.set();
            return bitset;
        }();
        static_assert(40 == VAL1.size());
        static_assert(40 == VAL1.count());
        static_assert(VAL1.all());
        static_assert(((1ULL << 40U) - 1ULL) == VAL1.to_ullong());
        static_assert(VAL1 == ALL_SET);
        EXPECT_EQ(std::hash<FixedBitset<40>>{}(VAL1), std::hash<FixedBitset<40>>{}(ALL_SET));

        constexpr FixedBitset<40> VAL2{1ULL << 50U};
        static_assert(0 == VAL2.count());
        static_assert(!VAL2.any());
        static_assert(VAL2.none());
        static_assert(VAL2 == FixedBitset<40>{});
        static_assert((VAL2 >> 20).none());
        static_assert(!(VAL2 >> 20).test(30));
        static_assert(0ULL == VAL2.to_ullong());
        EXPECT_EQ(std::hash<FixedBitset<40>>{}(VAL2),
                  std::hash<FixedBitset<40>>{}(FixedBitset<40>{}));
    }

    {
        constexpr FixedBitset<63> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(63 == VAL1.size());
        static_assert(63 == VAL1.count());
        static_assert(VAL1.all());
        static_assert(((1ULL << 63U) - 1ULL) == VAL1.to_ullong());

        constexpr FixedBitset<63> VAL2{1ULL << 63U};
        static_assert(0 == VAL2.count());
        static_assert(!VAL2.any());
        static_assert(VAL2.none());
        static_assert(VAL2 == FixedBitset<63>{});
    }

    {
        constexpr FixedBitset<64> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(64 == VAL1.size());
        static_assert(64 == VAL1.count());
        static_assert(VAL1.all());
        static_assert(0xFFFFFFFFFFFFFFFFULL == VAL1.to_ullong());
    }

    {
        constexpr FixedBitset<65> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(65 == VAL1.size());
        static_assert(64 == VAL1.count());
        static_assert(!VAL1.all());
        static_assert(!VAL1.test(64));
        static_assert(0xFFFFFFFFFFFFFFFFULL == VAL1.to_ullong());
    }

    {
        constexpr FixedBitset<128> VAL1{0xFFFFFFFFFFFFFFFFULL};
        static_assert(128 == VAL1.size());
        static_assert(64 == VAL1.count());
        static_assert(!VAL1.all());
        static_assert(0xFFFFFFFFFFFFFFFFULL == VAL1.to_ullong());
    }
}

TEST(FixedBitset, StringConstructor)
{
    {
        const std::string bit_string = "110010";  // [0,0,1,1,0,0,1,0]
        const FixedBitset<8> val1{bit_string};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(3, val1.count());
    }

    {
        const std::string bit_string = "110010";  // [0,0,0,0,0,0,1,0]
        const FixedBitset<8> val1{std::string{bit_string}, 2};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(1, val1.count());
    }
    {
        const std::string bit_string = "110010";  // [0,0,0,0,0,0,1,0]
        const std::bitset<8> val1{std::string{bit_string}, 2};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(1, val1.count());
    }

    {
        const std::string bit_string = "110010";  // [0,0,0,0,0,0,0,1]
        const FixedBitset<8> val1{bit_string, 2, 3};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(1, val1.count());
    }
    {
        const std::string bit_string = "110010";  // [0,0,0,0,0,0,0,1]
        const std::bitset<8> val1{bit_string, 2, 3};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(1, val1.count());
    }

    {
        const std::string bit_string = "aBaaBBaB";  // [0,1,0,0,1,1,0,1]
        const FixedBitset<8> val1{bit_string, 0, 8, 'a', 'B'};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(4, val1.count());
    }
    {
        const std::string bit_string = "aBaaBBaB";  // [0,1,0,0,1,1,0,1]
        const std::bitset<8> val1{bit_string, 0, 8, 'a', 'B'};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(4, val1.count());
    }
}

TEST(FixedBitset, StringConstructorPosOutOfBounds)
{
    EXPECT_DEATH((FixedBitset<8>{std::string{"110010"}, 9}), "");
}

namespace
{
// Names the Checking hook that was reached, so a death test can tell a rejected `pos` apart
// from an out of bounds read that happened to land on a character that is neither `elem0`
// nor `elem1`. A plain `EXPECT_DEATH(..., "")` cannot tell those two aborts apart.
template <typename /*T*/, std::size_t /*MAXIMUM_SIZE*/>
struct SequenceContainerReportingChecking
{
    [[noreturn]] static void out_of_range(const std::size_t /*index*/,
                                          const std::size_t /*size*/,
                                          const std_transition::source_location& /*loc*/)
    {
        std::cerr << "reached out_of_range\n";
        std::abort();
    }

    [[noreturn]] static void length_error(const std::size_t /*target_capacity*/,
                                          const std_transition::source_location& /*loc*/)
    {
        std::cerr << "reached length_error\n";
        std::abort();
    }

    [[noreturn]] static void empty_container_access(const std_transition::source_location& /*loc*/)
    {
        std::cerr << "reached empty_container_access\n";
        std::abort();
    }

    [[noreturn]] static void invalid_argument(const StringLiteral& /*error_message*/,
                                              const std_transition::source_location& /*loc*/)
    {
        std::cerr << "reached invalid_argument\n";
        std::abort();
    }
};

using ReportingBitset64 = FixedBitset<64, SequenceContainerReportingChecking<bool, 64>>;
}  // namespace

TEST(FixedBitset, StringConstructorPosPastEndOfString)
{
    // [bitset.cons] rejects `pos > str.size()`. `pos` is within BIT_COUNT here, so this only
    // reaches out_of_range if the bound comes from the string and not from size().
    EXPECT_DEATH((ReportingBitset64{std::string(24, '1'), 30}), "reached out_of_range");
}

TEST(FixedBitset, StringConstructorPosPastBitCount)
{
    // `pos` past BIT_COUNT is fine as long as it is within the string; `count` gets trimmed.
    {
        const std::string bit_string = "1111111111110011";
        const FixedBitset<8> val1{bit_string, 12};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(2, val1.count());
    }
    {
        const std::string bit_string = "1111111111110011";
        const std::bitset<8> val1{bit_string, 12};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(2, val1.count());
    }
}

TEST(FixedBitset, StringConstructorInvalidArgument)
{
    EXPECT_DEATH((FixedBitset<8>{std::string{"110020"}}), "");
}

TEST(FixedBitset, ConstCharPointerConstructor)
{
    {
        constexpr FixedBitset<8> VAL1{"110010"};  // [0,0,1,1,0,0,1,0]
        static_assert(8 == VAL1.size());
        static_assert(3 == VAL1.count());
    }

    {
        constexpr FixedBitset<8> VAL1{"110010", 2};
        static_assert(8 == VAL1.size());
        static_assert(2 == VAL1.count());
    }
    {
        const std::bitset<8> val1{"110010", 2};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(2, val1.count());
    }

    {
        constexpr FixedBitset<8> VAL1{"XXXXYYYY", 8, 'X', 'Y'};  // [0,0,0,0,1,1,1,1]
        static_assert(8 == VAL1.size());
        static_assert(4 == VAL1.count());
    }
    {
        const std::bitset<8> val1{"XXXXYYYY", 8, 'X', 'Y'};
        EXPECT_EQ(8, val1.size());
        EXPECT_EQ(4, val1.count());
    }
}

TEST(FixedBitset, ConstCharPointerConstructorInvalidArgument)
{
    EXPECT_DEATH((FixedBitset<8>{"110020"}), "");
}

TEST(FixedBitset, Equality)
{
    constexpr auto VAL1 = FixedBitset<4>{0b0011};
    constexpr auto VAL2 = FixedBitset<4>{VAL1};
    constexpr auto VAL3 = FixedBitset<4>{0b0100};

    // Capacity difference == incompatible types
    constexpr auto VAL4 = FixedBitset<8>{0b0011};
    (void)VAL4;

    static_assert(VAL1 == VAL2);
    static_assert(VAL1 != VAL3);
    // static_assert(VAL1 != VAL4); // Should not compile

    EXPECT_EQ(VAL1, VAL1);
    EXPECT_EQ(VAL1, VAL2);
    EXPECT_NE(VAL1, VAL3);  // Should not compile
    // EXPECT_NE(VAL1, VAL4);
}

TEST(FixedBitset, BracketOperator)
{
    {
        constexpr FixedBitset<8> VAL1{42};  // [0,0,1,0,1,0,1,0]
        static_assert(8 == VAL1.size());
        static_assert(3 == VAL1.count());
        static_assert(!VAL1[0]);
        static_assert(VAL1[1]);
        static_assert(!VAL1[2]);
        static_assert(VAL1[3]);
        static_assert(!VAL1[4]);
        static_assert(VAL1[5]);
        static_assert(!VAL1[6]);
        static_assert(!VAL1[7]);
    }

    {
        constexpr FixedBitset<8> VAL1{0xfff0};  // [1,1,1,1,0,0,0,0]
        static_assert(8 == VAL1.size());
        static_assert(4 == VAL1.count());
        static_assert(!VAL1[0]);
        static_assert(!VAL1[1]);
        static_assert(!VAL1[2]);
        static_assert(!VAL1[3]);
        static_assert(VAL1[4]);
        static_assert(VAL1[5]);
        static_assert(VAL1[6]);
        static_assert(VAL1[7]);
    }

    {
        FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
        EXPECT_FALSE(val1[0]);

        val1[0] = true;

        EXPECT_TRUE(val1[0]);
    }
}

TEST(FixedBitset, BracketOperatorOutOfBounds)
{
    {
        const FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
        EXPECT_DEATH((void)val1[15], "");
    }
    {
        FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
        EXPECT_DEATH((void)val1[15], "");
    }
}

TEST(FixedBitset, Test)
{
    {
        constexpr FixedBitset<8> VAL1{42};  // [0,0,1,0,1,0,1,0]
        static_assert(8 == VAL1.size());
        static_assert(3 == VAL1.count());
        static_assert(!VAL1.test(0));
        static_assert(VAL1.test(1));
        static_assert(!VAL1.test(2));
        static_assert(VAL1.test(3));
        static_assert(!VAL1.test(4));
        static_assert(VAL1.test(5));
        static_assert(!VAL1.test(6));
        static_assert(!VAL1.test(7));
    }

    {
        constexpr FixedBitset<8> VAL1{0xfff0};  // [1,1,1,1,0,0,0,0]
        static_assert(8 == VAL1.size());
        static_assert(4 == VAL1.count());
        static_assert(!VAL1.test(0));
        static_assert(!VAL1.test(1));
        static_assert(!VAL1.test(2));
        static_assert(!VAL1.test(3));
        static_assert(VAL1.test(4));
        static_assert(VAL1.test(5));
        static_assert(VAL1.test(6));
        static_assert(VAL1.test(7));
    }
}

TEST(FixedBitset, TestOutOfBounds)
{
    const FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
    EXPECT_DEATH((void)val1.test(15), "");
}

TEST(FixedBitset, All)
{
    constexpr FixedBitset<4> VAL1("0000");
    constexpr FixedBitset<4> VAL2("0101");
    constexpr FixedBitset<4> VAL3("1111");

    static_assert(!VAL1.all());
    static_assert(!VAL2.all());
    static_assert(VAL3.all());
}

TEST(FixedBitset, Any)
{
    constexpr FixedBitset<4> VAL1("0000");
    constexpr FixedBitset<4> VAL2("0101");
    constexpr FixedBitset<4> VAL3("1111");

    static_assert(!VAL1.any());
    static_assert(VAL2.any());
    static_assert(VAL3.any());
}

TEST(FixedBitset, None)
{
    constexpr FixedBitset<4> VAL1("0000");
    constexpr FixedBitset<4> VAL2("0101");
    constexpr FixedBitset<4> VAL3("1111");

    static_assert(VAL1.none());
    static_assert(!VAL2.none());
    static_assert(!VAL3.none());
}

TEST(FixedBitset, Count)
{
    {
        constexpr FixedBitset<8> VAL1{42};  // [0,0,1,0,1,0,1,0]
        static_assert(8 == VAL1.size());
        static_assert(3 == VAL1.count());
    }

    {
        constexpr FixedBitset<8> VAL1{0xfff0};  // [1,1,1,1,0,0,0,0]
        static_assert(8 == VAL1.size());
        static_assert(4 == VAL1.count());
    }
}

TEST(FixedBitset, Size)
{
    {
        constexpr FixedBitset<8> VAL1{42};  // [0,0,1,0,1,0,1,0]
        static_assert(8 == VAL1.size());
        static_assert(3 == VAL1.count());
    }

    {
        constexpr FixedBitset<8> VAL1{0xfff0};  // [1,1,1,1,0,0,0,0]
        static_assert(8 == VAL1.size());
        static_assert(4 == VAL1.count());
    }
}

TEST(FixedBitset, OperatorBitwiseAnd)
{
    constexpr FixedBitset<4> LEFT{"1101"};
    constexpr FixedBitset<4> RIGHT{"1011"};
    constexpr FixedBitset<4> EXPECTED{"1001"};

    static_assert(EXPECTED == (LEFT & RIGHT));
}

TEST(FixedBitset, OperatorBitwiseOr)
{
    constexpr FixedBitset<4> LEFT{"0101"};
    constexpr FixedBitset<4> RIGHT{"0011"};
    constexpr FixedBitset<4> EXPECTED{"0111"};

    static_assert(EXPECTED == (LEFT | RIGHT));
}

TEST(FixedBitset, OperatorBitwiseXor)
{
    constexpr FixedBitset<4> LEFT{"1100"};
    constexpr FixedBitset<4> RIGHT{"1010"};
    constexpr FixedBitset<4> EXPECTED{"0110"};

    static_assert(EXPECTED == (LEFT ^ RIGHT));
}

TEST(FixedBitset, OperatorBitwiseNot)
{
    constexpr FixedBitset<4> INPUT{"0101"};
    constexpr FixedBitset<4> EXPECTED{"1010"};

    static_assert(EXPECTED == (~INPUT));
}

TEST(FixedBitset, OperatorBinaryShiftLeft)
{
    constexpr FixedBitset<8> VAL1{"01110010"};
    constexpr FixedBitset<8> VAL2{"11100100"};
    constexpr FixedBitset<8> VAL3{"00100000"};
    constexpr FixedBitset<8> VAL4{"01000000"};
    constexpr FixedBitset<8> VAL5{"10000000"};
    constexpr FixedBitset<8> VAL6{"00000000"};

    static_assert(VAL2 == (VAL1 << 1));
    static_assert(VAL3 == (VAL2 << 3));
    static_assert(VAL4 == (VAL3 << 1));
    static_assert(VAL5 == (VAL4 << 1));
    static_assert(VAL6 == (VAL5 << 1));
}

TEST(FixedBitset, OperatorBinaryShiftRight)
{
    constexpr FixedBitset<8> VAL1{"01110010"};
    constexpr FixedBitset<8> VAL2{"00111001"};
    constexpr FixedBitset<8> VAL3{"00000111"};
    constexpr FixedBitset<8> VAL4{"00000011"};
    constexpr FixedBitset<8> VAL5{"00000001"};
    constexpr FixedBitset<8> VAL6{"00000000"};

    static_assert(VAL2 == (VAL1 >> 1));
    static_assert(VAL3 == (VAL2 >> 3));
    static_assert(VAL4 == (VAL3 >> 1));
    static_assert(VAL5 == (VAL4 >> 1));
    static_assert(VAL6 == (VAL5 >> 1));
}

TEST(FixedBitset, Set)
{
    {
        constexpr FixedBitset<4> RESULT = []()
        {
            FixedBitset<4> input{"0101"};
            input.set();
            return input;
        }();
        constexpr FixedBitset<4> EXPECTED{"1111"};

        static_assert(EXPECTED == RESULT);
    }

    {
        constexpr FixedBitset<4> RESULT = []()
        {
            FixedBitset<4> input{"0101"};
            input.set(0);
            input.set(1);
            return input;
        }();
        constexpr FixedBitset<4> EXPECTED{"0111"};

        static_assert(EXPECTED == RESULT);
    }
}

TEST(FixedBitset, SetOutOfBounds)
{
    FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
    EXPECT_DEATH((void)val1.set(15), "");
}

TEST(FixedBitset, Reset)
{
    {
        constexpr FixedBitset<4> RESULT = []()
        {
            FixedBitset<4> input{"0101"};
            input.reset();
            return input;
        }();
        constexpr FixedBitset<4> EXPECTED{"0000"};

        static_assert(EXPECTED == RESULT);
    }

    {
        constexpr FixedBitset<4> RESULT = []()
        {
            FixedBitset<4> input{"0101"};
            input.reset(0);
            input.reset(1);
            return input;
        }();
        constexpr FixedBitset<4> EXPECTED{"0100"};

        static_assert(EXPECTED == RESULT);
    }
}

TEST(FixedBitset, ResetOutOfBounds)
{
    FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
    EXPECT_DEATH((void)val1.reset(15), "");
}

TEST(FixedBitset, Flip)
{
    {
        constexpr FixedBitset<4> RESULT = []()
        {
            FixedBitset<4> input{"0101"};
            input.flip();
            return input;
        }();
        constexpr FixedBitset<4> EXPECTED{"1010"};

        static_assert(EXPECTED == RESULT);
    }

    {
        constexpr FixedBitset<4> RESULT = []()
        {
            FixedBitset<4> input{"0101"};
            input.flip(0);
            input.flip(1);
            return input;
        }();
        constexpr FixedBitset<4> EXPECTED{"0110"};

        static_assert(EXPECTED == RESULT);
    }
}

TEST(FixedBitset, FlipOutOfBounds)
{
    FixedBitset<8> val1{0xfff0};  // [1,1,1,1,0,0,0,0]
    EXPECT_DEATH((void)val1.flip(15), "");
}

TEST(FixedBitset, ToString)
{
    const FixedBitset<8> val1{"00101010"};
    EXPECT_EQ("**1*1*1*", val1.to_string('*'));
    EXPECT_EQ("OOXOXOXO", val1.to_string('O', 'X'));
}

TEST(FixedBitset, ToUlong)
{
    const FixedBitset<8> val1{"00101010"};
    EXPECT_EQ(42, val1.to_ulong());

    constexpr std::uint32_t MAX_U32 = (std::numeric_limits<std::uint32_t>::max)();
    static_assert(0U == FixedBitset<0>{0xFFFFFFFFFFFFFFFFULL}.to_ulong());
    static_assert(MAX_U32 == FixedBitset<32>{MAX_U32}.to_ulong());
    static_assert(MAX_U32 == FixedBitset<33>{MAX_U32}.to_ulong());
    static_assert(0U == FixedBitset<40>{1ULL << 50U}.to_ulong());
    static_assert(MAX_U32 == FixedBitset<64>{MAX_U32}.to_ulong());
    static_assert(MAX_U32 == FixedBitset<128>{MAX_U32}.to_ulong());
}

TEST(FixedBitset, ToUlongOverflow)
{
    {
        FixedBitset<128> val1{42};
        val1.flip();
        EXPECT_DEATH((void)val1.to_ulong(), "");
    }

    {
        using ReportingBitset33 = FixedBitset<33, SequenceContainerReportingChecking<bool, 33>>;
        const ReportingBitset33 val1{1ULL << 32U};
        EXPECT_DEATH((void)val1.to_ulong(), "reached invalid_argument");
    }

    {
        using ReportingBitset40 = FixedBitset<40, SequenceContainerReportingChecking<bool, 40>>;
        const ReportingBitset40 val1{0xFFFFFFFFFFFFFFFFULL};
        EXPECT_DEATH((void)val1.to_ulong(), "reached invalid_argument");
    }

    {
        const ReportingBitset64 val1{1ULL << 32U};
        EXPECT_DEATH((void)val1.to_ulong(), "reached invalid_argument");
    }

    {
        const ReportingBitset64 val1{1ULL << 40U};
        EXPECT_DEATH((void)val1.to_ulong(), "reached invalid_argument");
    }

    {
        using ReportingBitset128 = FixedBitset<128, SequenceContainerReportingChecking<bool, 128>>;
        const ReportingBitset128 val1{1ULL << 32U};
        EXPECT_DEATH((void)val1.to_ulong(), "reached invalid_argument");
    }
}

TEST(FixedBitset, ToUllong)
{
    const FixedBitset<8> val1{"00101010"};
    EXPECT_EQ(42, val1.to_ullong());
}

TEST(FixedBitset, ToUllongOverflow)
{
    FixedBitset<128> val1{42};
    val1.flip();
    EXPECT_DEATH((void)val1.to_ullong(), "");
}

TEST(FixedBitset, StdHash)
{
    const FixedBitset<8> val1{"00101010"};
    ASSERT_EQ(42, std::hash<FixedBitset<8>>{}(val1));
}

namespace
{
template <std::size_t BIT_COUNT>
struct FixedBitsetDerived
  : public FixedBitset<BIT_COUNT,
                       customize::SequenceContainerAbortChecking<bool, BIT_COUNT>,
                       FixedBitsetDerived<BIT_COUNT>>
{
    using Base = FixedBitset<BIT_COUNT,
                             customize::SequenceContainerAbortChecking<bool, BIT_COUNT>,
                             FixedBitsetDerived<BIT_COUNT>>;
    constexpr FixedBitsetDerived() noexcept
      : Base()
    {
    }  // construct with all false values
};
}  // namespace

template <typename T>
struct FixedBitsetFluentReturnTypeFixture : public ::testing::Test
{
};
TYPED_TEST_SUITE_P(FixedBitsetFluentReturnTypeFixture);

TYPED_TEST_P(FixedBitsetFluentReturnTypeFixture, FixedBitsetFluentReturnType)
{
    using BitsetT = TypeParam;

    BitsetT val1{};
    const BitsetT val2{};

    BitsetT ret{};
    ret = val1.set(1);
    ret = val1.flip();
    ret = val1.reset();

    ret = val1 &= val2;
    ret = val1 |= val2;
    ret = val1 ^= val2;
    ret = ~val1;

    ret = val1 << 1;
    ret = val1 <<= 1;
    ret = val1 >> 1;
    ret = val1 >>= 1;

    ret = val1 & val2;
    ret = val1 | val2;
    ret = val1 ^ val2;

    static_assert(std::same_as<std::decay_t<decltype(ret)>, BitsetT>);
}

REGISTER_TYPED_TEST_SUITE_P(FixedBitsetFluentReturnTypeFixture, FixedBitsetFluentReturnType);

using FixedBitsetFluentReturnTypeTypes =
    testing::Types<std::bitset<15>, FixedBitset<15>, FixedBitsetDerived<8>>;

INSTANTIATE_TYPED_TEST_SUITE_P(FixedBitset,
                               FixedBitsetFluentReturnTypeFixture,
                               FixedBitsetFluentReturnTypeTypes,
                               NameProviderForTypeParameterizedTest);

}  // namespace fixed_containers
