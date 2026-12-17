#pragma once

#include "fixed_containers/fixed_bitset.hpp"
#include "fixed_containers/fixed_regex_traits.hpp"
#include "fixed_containers/fixed_string.hpp"
#include "fixed_containers/regex_checking.hpp"
#include "fixed_containers/source_location.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <climits>
#include <cstddef>
#include <cstdlib>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <regex>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace fixed_containers::fixed_regex_detail
{
inline constexpr std::size_t NONE = (std::numeric_limits<std::size_t>::max)();

enum class Op : unsigned char
{
    EMPTY,
    CHARACTER,
    ANY,
    CHAR_CLASS,
    BEGIN,
    END,
    WORD_BOUNDARY,
    BACKREF,
    CONCAT,
    ALTERNATE,
    GROUP,
    REPEAT,
    LOOK,
    SAVE_BEGIN,
    SAVE_END,
    REPEAT_ENTER,
    REPEAT_BODY,
    REPEAT_STEP,
    SIMPLE_REPEAT,
    LOOK_END,
    ACCEPT
};

// Parsing builds a tree using left/right as child indices. Lowering reuses the
// representation for instructions. The usual successor is left, and right is
// an operand (byte, class, group or repeat index) or a second branch target.
struct Node
{
    Op op = Op::EMPTY;
    std::size_t left = 0;
    std::size_t right = 0;
    std::size_t minimum = 0;
    std::size_t maximum = 0;
    std::size_t capture_begin = 0;
    std::size_t capture_end = 0;
    bool negative = false;
    bool lazy = false;
};

using CharSet = FixedBitset<256>;

template <class Regex, std::bidirectional_iterator It>
struct Machine;
}  // namespace fixed_containers::fixed_regex_detail

namespace fixed_containers
{
namespace regex_constants = std::regex_constants;

// MAXIMUM_PATTERN_LENGTH is measured in bytes. MAXIMUM_STACK_SIZE bounds both
// backtracking choices and their undo records. MAXIMUM_OPERATIONS bounds the
// work of a single regex_match/regex_search call, including all search positions.
template <std::size_t MAXIMUM_PATTERN_LENGTH,
          std::size_t MAXIMUM_STACK_SIZE = 1024,
          class Traits = FixedRegexTraits,
          customize::RegexChecking CheckingType = customize::RegexAbortChecking,
          std::size_t MAXIMUM_OPERATIONS = 1'000'000>
class FixedRegex
{
    template <class Regex, std::bidirectional_iterator It>
    friend struct fixed_regex_detail::Machine;

    using Op = fixed_regex_detail::Op;
    using Node = fixed_regex_detail::Node;
    using CharSet = fixed_regex_detail::CharSet;
    static constexpr auto NONE = fixed_regex_detail::NONE;
    static_assert(MAXIMUM_PATTERN_LENGTH <= (NONE - 4) / 4);
    static constexpr std::size_t PROGRAM_CAPACITY = (4 * MAXIMUM_PATTERN_LENGTH) + 4;
    static_assert(CHAR_BIT == 8, "FixedRegex operates on 8-bit code units");
    static_assert(std::is_same_v<typename Traits::char_type, char>);

public:
    using value_type = char;
    using traits_type = Traits;
    using string_type = FixedString<MAXIMUM_PATTERN_LENGTH>;
    using flag_type = regex_constants::syntax_option_type;
    using locale_type = typename traits_type::locale_type;
    using checking_type = CheckingType;

    // Preserve the std::basic_regex flag names for source compatibility.
    // NOLINTBEGIN(readability-identifier-naming)
    static constexpr flag_type icase = regex_constants::icase;
    static constexpr flag_type nosubs = regex_constants::nosubs;
    static constexpr flag_type optimize = regex_constants::optimize;
    static constexpr flag_type collate = regex_constants::collate;
    static constexpr flag_type ECMAScript = regex_constants::ECMAScript;
    static constexpr flag_type basic = regex_constants::basic;
    static constexpr flag_type extended = regex_constants::extended;
    static constexpr flag_type awk = regex_constants::awk;
    static constexpr flag_type grep = regex_constants::grep;
    static constexpr flag_type egrep = regex_constants::egrep;
    static constexpr flag_type multiline = regex_constants::multiline;
    // NOLINTEND(readability-identifier-naming)

    [[nodiscard]] static constexpr std::size_t static_max_size() noexcept
    {
        return MAXIMUM_PATTERN_LENGTH;
    }
    [[nodiscard]] static constexpr std::size_t static_max_captures() noexcept
    {
        return MAXIMUM_PATTERN_LENGTH / 2;
    }
    [[nodiscard]] static constexpr std::size_t static_max_stack_size() noexcept
    {
        return MAXIMUM_STACK_SIZE;
    }
    [[nodiscard]] static constexpr std::size_t static_max_operations() noexcept
    {
        return MAXIMUM_OPERATIONS;
    }

private:
    // Indices keep the compiled expression independent of its address. An empty
    // pattern has an ACCEPT instruction, distinct from an uncompiled expression.
    struct Program
    {
        std::array<Node, PROGRAM_CAPACITY> instructions{};
        std::array<CharSet, MAXIMUM_PATTERN_LENGTH + 1> classes{};
        std::size_t entry = NONE;
        unsigned int captures = 0;
        flag_type flags = ECMAScript;

        [[nodiscard]] constexpr bool has(flag_type flag) const
        {
            return (flags & flag) != flag_type{};
        }
        [[nodiscard]] constexpr bool ecma() const
        {
            return (flags & (basic | extended | awk | grep | egrep)) == flag_type{};
        }
        [[nodiscard]] constexpr char translated(char character, const Traits& traits) const
        {
            if (has(icase))
            {
                return traits.translate_nocase(character);
            }
            if (has(collate))
            {
                return traits.translate(character);
            }
            return character;
        }
    };

public:  // Public so this type is structural and can be used in template parameters
    Program IMPLEMENTATION_DETAIL_DO_NOT_USE_program_{};
    traits_type IMPLEMENTATION_DETAIL_DO_NOT_USE_traits_{};

public:
    constexpr FixedRegex() = default;
    constexpr explicit FixedRegex(const char* pattern, flag_type options = ECMAScript)
    {
        assign(pattern, options);
    }
    constexpr FixedRegex(const char* pattern, std::size_t count, flag_type options = ECMAScript)
    {
        assign(pattern, count, options);
    }
    constexpr explicit FixedRegex(std::string_view pattern, flag_type options = ECMAScript)
    {
        assign(pattern, options);
    }
    template <class ST, class SA>
    constexpr explicit FixedRegex(const std::basic_string<char, ST, SA>& pattern,
                                  flag_type options = ECMAScript)
      : FixedRegex(std::string_view(pattern.data(), pattern.size()), options)
    {
    }
    template <std::input_iterator InputIt>
    constexpr FixedRegex(InputIt first, InputIt last, flag_type options = ECMAScript)
    {
        assign(first, last, options);
    }
    constexpr FixedRegex(std::initializer_list<char> pattern, flag_type options = ECMAScript)
      : FixedRegex(pattern.begin(), pattern.end(), options)
    {
    }
    constexpr FixedRegex& operator=(const char* pattern)
    {
        assign(pattern);
        return *this;
    }
    constexpr FixedRegex& operator=(std::string_view pattern)
    {
        assign(pattern);
        return *this;
    }
    constexpr FixedRegex& operator=(std::initializer_list<char> pattern)
    {
        assign(pattern);
        return *this;
    }
    constexpr FixedRegex& assign(const FixedRegex& other)
    {
        *this = other;
        return *this;
    }
    constexpr FixedRegex& assign(FixedRegex&& other) noexcept(
        std::is_nothrow_move_assignable_v<Traits>)
    {
        *this = std::move(other);
        return *this;
    }
    constexpr FixedRegex& assign(const char* pattern, flag_type options = ECMAScript)
    {
        // A bounded scan also rejects overlong null-terminated patterns without
        // walking an arbitrarily large string before detecting capacity overflow.
        std::size_t count = 0;
        while (*std::next(pattern, static_cast<std::ptrdiff_t>(count)) != '\0')
        {
            if (count == MAXIMUM_PATTERN_LENGTH)
            {
                fail(regex_constants::error_space);
            }
            ++count;
        }
        return assign(std::string_view(pattern, count), options);
    }
    constexpr FixedRegex& assign(const char* pattern,
                                 std::size_t count,
                                 flag_type options = ECMAScript)
    {
        if (count > MAXIMUM_PATTERN_LENGTH)
        {
            fail(regex_constants::error_space);
        }
        return assign(std::string_view(pattern, count), options);
    }
    constexpr FixedRegex& assign(std::string_view pattern, flag_type options = ECMAScript)
    {
        if (pattern.size() > MAXIMUM_PATTERN_LENGTH)
        {
            fail(regex_constants::error_space);
        }

        // Commit only after parsing succeeds, including with a throwing policy.
        Program compiled{.flags = options};
        Parser parser{compiled, traits(), pattern};
        parser.compile();
        program() = std::move(compiled);
        return *this;
    }
    template <class ST, class SA>
    constexpr FixedRegex& assign(const std::basic_string<char, ST, SA>& pattern,
                                 flag_type options = ECMAScript)
    {
        return assign(std::string_view(pattern.data(), pattern.size()), options);
    }
    template <std::input_iterator InputIt>
    constexpr FixedRegex& assign(InputIt first, InputIt last, flag_type options = ECMAScript)
    {
        string_type pattern{};
        for (; first != last; std::ranges::advance(first, 1))
        {
            if (pattern.size() == MAXIMUM_PATTERN_LENGTH)
            {
                fail(regex_constants::error_space);
            }
            pattern.push_back(*first);
        }
        return assign(std::string_view(pattern), options);
    }
    constexpr FixedRegex& assign(std::initializer_list<char> pattern,
                                 flag_type options = ECMAScript)
    {
        return assign(pattern.begin(), pattern.end(), options);
    }
    [[nodiscard]] constexpr unsigned int mark_count() const noexcept { return program().captures; }
    [[nodiscard]] constexpr flag_type flags() const noexcept { return program().flags; }
    constexpr locale_type imbue(locale_type loc)
    {
        auto previous = traits().imbue(loc);
        program().entry = NONE;
        program().captures = 0;
        return previous;
    }
    [[nodiscard]] constexpr locale_type getloc() const { return traits().getloc(); }
    constexpr void swap(FixedRegex& other) noexcept(std::is_nothrow_swappable_v<Traits>)
    {
        using std::swap;
        swap(traits(), other.traits());
        swap(program().instructions, other.program().instructions);
        swap(program().classes, other.program().classes);
        swap(program().entry, other.program().entry);
        swap(program().captures, other.program().captures);
        swap(program().flags, other.program().flags);
    }

#if defined(_MSC_VER)
    // The fallback abort is unreachable for [[noreturn]] policies, but is needed
    // if a custom policy returns. MSVC's code-generation warning must be disabled
    // before the function definition, not just at the abort call.
#pragma warning(push)
#pragma warning(disable : 4702)
#endif
    [[noreturn]] static void fail(
        regex_constants::error_type code,
        const std_transition::source_location& loc = std_transition::source_location::current())
    {
        CheckingType::regex_error(code, loc);
        std::abort();  // A checking policy must not return.
    }
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

private:
    [[nodiscard]] constexpr Program& program() { return IMPLEMENTATION_DETAIL_DO_NOT_USE_program_; }
    [[nodiscard]] constexpr const Program& program() const
    {
        return IMPLEMENTATION_DETAIL_DO_NOT_USE_program_;
    }
    [[nodiscard]] constexpr traits_type& traits()
    {
        return IMPLEMENTATION_DETAIL_DO_NOT_USE_traits_;
    }
    [[nodiscard]] constexpr const traits_type& traits() const
    {
        return IMPLEMENTATION_DETAIL_DO_NOT_USE_traits_;
    }

    struct Parser
    {
        Program& program;
        const Traits& traits;
        std::string_view pattern;
        std::array<Node, (2 * MAXIMUM_PATTERN_LENGTH) + 1> nodes{};
        std::array<bool, static_max_captures() + 1> closed{};
        std::size_t node_count = 0;
        std::size_t instruction_count = 0;
        std::size_t class_count = 0;
        std::size_t pos = 0;
        std::size_t captures = 0;

        [[nodiscard]] constexpr char translated(char character) const
        {
            return program.translated(character, traits);
        }
        [[nodiscard]] constexpr bool basic_syntax() const { return program.has(basic | grep); }
        [[nodiscard]] constexpr bool at_end() const { return pos == pattern.size(); }
        [[nodiscard]] constexpr bool escaped_token(char character) const
        {
            return basic_syntax() &&
                   (character == '(' || character == ')' || character == '{' || character == '}');
        }
        [[nodiscard]] constexpr bool token(char character) const
        {
            if (at_end())
            {
                return false;
            }
            if (escaped_token(character))
            {
                return pattern[pos] == '\\' && pos + 1 < pattern.size() &&
                       pattern[pos + 1] == character;
            }
            return pattern[pos] == character;
        }
        constexpr void consume(char character) { pos += escaped_token(character) ? 2 : 1; }
        [[nodiscard]] constexpr bool alternation() const
        {
            return (!basic_syntax() && token('|')) || (program.has(grep | egrep) && token('\n'));
        }
        constexpr std::size_t node(Node value)
        {
            if (node_count == nodes.size())
            {
                fail(regex_constants::error_space);
            }
            nodes[node_count] = value;
            return node_count++;
        }
        constexpr std::size_t emit(Node value)
        {
            if (instruction_count == program.instructions.size())
            {
                fail(regex_constants::error_space);
            }

            program.instructions[instruction_count] = value;
            return instruction_count++;
        }
        constexpr void compile()
        {
            const auto grammars =
                program.flags & (ECMAScript | basic | extended | awk | grep | egrep);
            const auto bits = static_cast<unsigned int>(grammars);
            if (std::popcount(bits) > 1)
            {
                fail(regex_constants::error_ctype);
            }

            const auto root = expression();
            if (!at_end())
            {
                fail(regex_constants::error_paren);
            }

            program.entry = lower(root, emit(Node{.op = Op::ACCEPT}));
            program.captures = static_cast<unsigned int>(captures);
        }
        // Recursive descent follows nested groups. Each cycle consumes pattern
        // characters, so the depth is bounded by MAXIMUM_PATTERN_LENGTH.
        // NOLINTNEXTLINE(misc-no-recursion)
        constexpr std::size_t expression()
        {
            auto left = sequence();
            while (alternation())
            {
                ++pos;
                const auto right = sequence();
                left = node(Node{.op = Op::ALTERNATE, .left = left, .right = right});
            }
            return left;
        }
        // NOLINTNEXTLINE(misc-no-recursion)
        constexpr std::size_t sequence()
        {
            std::size_t result = NONE;
            while (!at_end() && !token(')') && !alternation())
            {
                const auto next = term(result == NONE);
                result = result == NONE
                             ? next
                             : node(Node{.op = Op::CONCAT, .left = result, .right = next});
            }
            return result == NONE ? node(Node{}) : result;
        }
        constexpr std::size_t number()
        {
            if (at_end() || traits.value(pattern[pos], 10) < 0)
            {
                fail(regex_constants::error_badbrace);
            }

            std::size_t value = 0;
            while (!at_end())
            {
                const int digit = traits.value(pattern[pos], 10);
                if (digit < 0)
                {
                    break;
                }

                if (value > (NONE - 1 - static_cast<std::size_t>(digit)) / 10)
                {
                    fail(regex_constants::error_badbrace);
                }

                value = (value * 10) + static_cast<std::size_t>(digit);
                ++pos;
            }
            return value;
        }
        // NOLINTNEXTLINE(misc-no-recursion)
        constexpr std::size_t term(bool sequence_start)
        {
            const auto capture_begin = captures + 1;
            const auto child = atom(sequence_start);
            const bool repeated =
                token('*') || token('{') || (!basic_syntax() && (token('+') || token('?')));
            if (!repeated)
            {
                return child;
            }

            if (nodes[child].op == Op::BEGIN || nodes[child].op == Op::END ||
                nodes[child].op == Op::WORD_BOUNDARY)
            {
                fail(regex_constants::error_badrepeat);
            }

            std::size_t minimum = 0;
            std::size_t maximum = NONE;
            if (token('{'))
            {
                consume('{');
                minimum = number();
                maximum = minimum;

                if (token(','))
                {
                    ++pos;
                    maximum = token('}') ? NONE : number();
                }

                if (!token('}'))
                {
                    fail(regex_constants::error_brace);
                }

                consume('}');

                if (maximum < minimum)
                {
                    fail(regex_constants::error_badbrace);
                }
            }
            else
            {
                if (token('+'))
                {
                    minimum = 1;
                }

                if (token('?'))
                {
                    maximum = 1;
                }

                ++pos;
            }

            const bool lazy = program.ecma() && token('?');
            if (lazy)
            {
                ++pos;
            }

            return node(Node{.op = Op::REPEAT,
                             .left = child,
                             .minimum = minimum,
                             .maximum = maximum,
                             .capture_begin = capture_begin,
                             .capture_end = captures + 1,
                             .lazy = lazy});
        }

        // NOLINTNEXTLINE(misc-no-recursion)
        constexpr std::size_t atom(bool sequence_start)
        {
            if (token('('))
            {
                consume('(');

                Op kind = Op::GROUP;
                bool negative = false;
                bool capturing = !program.has(nosubs);

                if (program.ecma() && token('?'))
                {
                    ++pos;
                    capturing = false;
                    if (token(':'))
                    {
                        ++pos;
                    }
                    else if (token('=') || token('!'))
                    {
                        kind = Op::LOOK;
                        negative = token('!');
                        ++pos;
                    }
                    else
                    {
                        fail(regex_constants::error_paren);
                    }
                }

                const auto group = capturing ? ++captures : 0;
                if (captures > static_max_captures())
                {
                    fail(regex_constants::error_space);
                }

                const auto child = expression();
                if (!token(')'))
                {
                    fail(regex_constants::error_paren);
                }

                consume(')');

                if (capturing)
                {
                    closed[group] = true;
                }

                return node(Node{.op = kind, .left = child, .right = group, .negative = negative});
            }

            if (token('['))
            {
                return character_class();
            }

            const char character = pattern[pos++];
            if (character == '\\')
            {
                return escape(false);
            }
            if (character == '.')
            {
                return node(Node{.op = Op::ANY});
            }
            if (character == '^' && (!basic_syntax() || sequence_start))
            {
                return node(Node{.op = Op::BEGIN});
            }
            if (character == '$' && (!basic_syntax() || at_end() || token(')') || alternation()))
            {
                return node(Node{.op = Op::END});
            }
            if (character == '*' && basic_syntax() && sequence_start)
            {
                return literal(character);
            }
            if (character == '*' ||
                (!basic_syntax() && (character == '+' || character == '?' || character == '{')))
            {
                fail(regex_constants::error_badrepeat);
            }

            return literal(character);
        }
        constexpr std::size_t literal(char character)
        {
            return node(Node{.op = Op::CHARACTER, .right = static_cast<unsigned char>(character)});
        }
        constexpr std::size_t store_class(const CharSet& set)
        {
            if (class_count == program.classes.size())
            {
                fail(regex_constants::error_space);
            }

            program.classes[class_count] = set;
            return node(Node{.op = Op::CHAR_CLASS, .right = class_count++});
        }
        constexpr CharSet named_class(std::string_view name, bool negate = false)
        {
            const auto mask = traits.lookup_classname(name.begin(), name.end(), program.has(icase));
            if (mask == typename Traits::char_class_type{})
            {
                fail(regex_constants::error_ctype);
            }

            CharSet result{};
            for (std::size_t i = 0; i < 256; ++i)
            {
                if (traits.isctype(static_cast<char>(i), mask) != negate)
                {
                    result.set(static_cast<unsigned char>(i));
                }
            }

            return result;
        }
        constexpr std::size_t escape(bool in_class)
        {
            if (at_end())
            {
                fail(regex_constants::error_escape);
            }

            const char character = pattern[pos++];
            if (program.ecma())
            {
                switch (character)
                {
                case 'b':
                    return in_class ? literal('\b') : node(Node{.op = Op::WORD_BOUNDARY});
                case 'B':
                    if (!in_class)
                    {
                        return node(Node{.op = Op::WORD_BOUNDARY, .negative = true});
                    }
                    return literal(character);
                case 'd':
                case 'D':
                    return store_class(named_class("d", character == 'D'));
                case 's':
                case 'S':
                    return store_class(named_class("s", character == 'S'));
                case 'w':
                case 'W':
                    return store_class(named_class("w", character == 'W'));
                case 'x':
                case 'u':
                {
                    unsigned int value = 0;
                    const int count = character == 'x' ? 2 : 4;
                    for (int i = 0; i < count; ++i)
                    {
                        if (at_end())
                        {
                            fail(regex_constants::error_escape);
                        }

                        const int digit = traits.value(pattern[pos++], 16);
                        if (digit < 0)
                        {
                            fail(regex_constants::error_escape);
                        }

                        value = (value * 16) + static_cast<unsigned int>(digit);
                    }

                    if (value > 255)
                    {
                        fail(regex_constants::error_escape);
                    }

                    return literal(static_cast<char>(value));
                }
                case 'c':
                    if (at_end() || ((pattern[pos] < 'a' || pattern[pos] > 'z') &&
                                     (pattern[pos] < 'A' || pattern[pos] > 'Z')))
                    {
                        fail(regex_constants::error_escape);
                    }

                    return literal(
                        static_cast<char>(static_cast<unsigned char>(pattern[pos++]) % 32));
                case '0':
                    return literal('\0');
                default:
                    break;
                }
            }

            if (program.ecma() || program.has(awk))
            {
                switch (character)
                {
                case 'f':
                    return literal('\f');
                case 'n':
                    return literal('\n');
                case 'r':
                    return literal('\r');
                case 't':
                    return literal('\t');
                case 'v':
                    return literal('\v');
                default:
                    break;
                }
            }

            if (program.has(awk))
            {
                if (character == 'a')
                {
                    return literal('\a');
                }
                if (character == 'b')
                {
                    return literal('\b');
                }
                if (character >= '0' && character <= '7')
                {
                    auto value = static_cast<unsigned int>(character - '0');
                    for (int i = 1;
                         i < 3 && !at_end() && pattern[pos] >= '0' && pattern[pos] <= '7';
                         ++i)
                    {
                        value = (value * 8) + static_cast<unsigned int>(pattern[pos++] - '0');
                    }
                    if (value > 255)
                    {
                        fail(regex_constants::error_escape);
                    }
                    return literal(static_cast<char>(value));
                }
            }

            // Like libc++, also accept single-digit backreferences in ERE/egrep.
            // POSIX leaves these escapes undefined; awk uses octal escapes instead.
            if (!program.has(awk) && character >= '1' && character <= '9')
            {
                auto group = static_cast<std::size_t>(character - '0');
                if (program.ecma())
                {
                    while (!at_end() && pattern[pos] >= '0' && pattern[pos] <= '9')
                    {
                        if (group > static_max_captures())
                        {
                            fail(regex_constants::error_backref);
                        }
                        group = (group * 10) + static_cast<std::size_t>(pattern[pos++] - '0');
                    }
                }
                if (in_class || group > captures || !closed[group])
                {
                    fail(regex_constants::error_backref);
                }
                return node(Node{.op = Op::BACKREF, .right = group});
            }

            constexpr std::string_view ESCAPABLE = ".^$[]()|*+?{}\\";
            if (!program.ecma() && std::ranges::find(ESCAPABLE, character) == ESCAPABLE.end())
            {
                fail(regex_constants::error_escape);
            }

            return literal(character);
        }

        struct ClassAtom
        {
            CharSet characters{};
            int character = -1;
        };

        constexpr ClassAtom class_atom()
        {
            if (at_end())
            {
                fail(regex_constants::error_brack);
            }

            if (token('[') && pos + 1 < pattern.size() &&
                (pattern[pos + 1] == ':' || pattern[pos + 1] == '.' || pattern[pos + 1] == '='))
            {
                const char kind = pattern[pos + 1];
                pos += 2;

                const auto begin = pos;
                while (pos + 1 < pattern.size() &&
                       (pattern[pos] != kind || pattern[pos + 1] != ']'))
                {
                    ++pos;
                }

                if (pos + 1 >= pattern.size())
                {
                    fail(regex_constants::error_brack);
                }

                const auto name = pattern.substr(begin, pos - begin);
                pos += 2;
                if (kind == ':')
                {
                    return {named_class(name), -1};
                }

                const auto symbol = traits.lookup_collatename(name.begin(), name.end());
                if (symbol.size() != 1)
                {
                    fail(regex_constants::error_collate);
                }
                if (kind == '.')
                {
                    return single_character(symbol[0]);
                }

                const auto primary = traits.transform_primary(symbol.begin(), symbol.end());
                if (primary.empty())
                {
                    fail(regex_constants::error_collate);
                }

                ClassAtom result{};
                for (std::size_t i = 0; i < 256; ++i)
                {
                    const auto character = static_cast<char>(i);
                    if (traits.transform_primary(&character, std::next(&character)) == primary)
                    {
                        result.characters.set(static_cast<unsigned char>(i));
                    }
                }

                return result;
            }

            const char character = pattern[pos++];
            if (character == '\\' && (program.ecma() || program.has(awk)))
            {
                const auto escaped = escape(true);
                const auto& value = nodes[escaped];
                if (value.op == Op::CHARACTER)
                {
                    return single_character(static_cast<char>(value.right));
                }

                if (value.op != Op::CHAR_CLASS)
                {
                    fail(regex_constants::error_escape);
                }

                return {program.classes[value.right], -1};
            }

            return single_character(character);
        }

        [[nodiscard]] static constexpr ClassAtom single_character(char character)
        {
            return {.character = static_cast<unsigned char>(character)};
        }

        constexpr void add_range(CharSet& result, int lower, int upper) const
        {
            if (lower < 0 || upper < 0)
            {
                fail(regex_constants::error_range);
            }

            if (program.has(collate))
            {
                const auto key = [this](int value)
                {
                    const char character = translated(static_cast<char>(value));
                    return traits.transform(&character, std::next(&character));
                };
                const auto low_key = key(lower);
                const auto high_key = key(upper);
                if (high_key < low_key)
                {
                    fail(regex_constants::error_range);
                }
                for (int i = 0; i < 256; ++i)
                {
                    const auto candidate = key(i);
                    if (!(candidate < low_key) && !(high_key < candidate))
                    {
                        result.set(static_cast<unsigned char>(i));
                    }
                }
                return;
            }

            if (lower > upper)
            {
                fail(regex_constants::error_range);
            }
            // Fold every byte in the written range, preserving punctuation in [A-z].
            CharSet folded{};
            for (int i = lower; i <= upper; ++i)
            {
                folded.set(static_cast<unsigned char>(translated(static_cast<char>(i))));
            }
            if (!program.has(icase))
            {
                result |= folded;
                return;
            }
            for (std::size_t i = 0; i < folded.size(); ++i)
            {
                if (folded.test(static_cast<unsigned char>(translated(static_cast<char>(i)))))
                {
                    result.set(i);
                }
            }
        }

        constexpr void add_character(CharSet& result, int character) const
        {
            if (!program.has(icase | collate))
            {
                result.set(static_cast<unsigned char>(character));
                return;
            }
            const auto target = translated(static_cast<char>(character));
            for (std::size_t i = 0; i < result.size(); ++i)
            {
                if (translated(static_cast<char>(i)) == target)
                {
                    result.set(i);
                }
            }
        }

        constexpr std::size_t character_class()
        {
            ++pos;

            const bool negative = token('^');
            if (negative)
            {
                ++pos;
            }

            CharSet result{};
            bool first = true;
            while (!at_end() && (!token(']') || (first && !program.ecma())))
            {
                const auto left = class_atom();
                first = false;

                if (token('-') && pos + 1 < pattern.size() && pattern[pos + 1] != ']')
                {
                    ++pos;

                    const auto right = class_atom();
                    add_range(result, left.character, right.character);
                }
                else if (left.character >= 0)
                {
                    add_character(result, left.character);
                }
                else
                {
                    result |= left.characters;
                }
            }

            if (!token(']'))
            {
                fail(regex_constants::error_brack);
            }

            ++pos;

            if (negative)
            {
                result.flip();
            }

            return store_class(result);
        }

        // Recursion visits only children in the bounded, acyclic parse tree.
        // NOLINTNEXTLINE(misc-no-recursion)
        constexpr std::size_t lower(std::size_t index, std::size_t next)
        {
            auto value = nodes[index];
            switch (value.op)
            {
            case Op::EMPTY:
                return next;
            case Op::CONCAT:
                return lower(value.left, lower(value.right, next));
            case Op::ALTERNATE:
                value.left = lower(value.left, next);
                value.right = lower(value.right, next);
                return emit(value);
            case Op::GROUP:
            {
                if (value.right == 0)
                {
                    return lower(value.left, next);
                }
                const auto end = emit(Node{.op = Op::SAVE_END, .left = next, .right = value.right});
                const auto body = lower(value.left, end);
                return emit(Node{.op = Op::SAVE_BEGIN, .left = body, .right = value.right});
            }
            case Op::REPEAT:
            {
                const auto atom = nodes[value.left];
                if (atom.op == Op::CHARACTER || atom.op == Op::ANY || atom.op == Op::CHAR_CLASS)
                {
                    // A single-code-unit atom needs only one resumable choice,
                    // not a stack entry per input character.
                    value.op = Op::SIMPLE_REPEAT;
                    value.right = emit(atom);
                    value.left = next;
                    return emit(value);
                }

                const auto repeat = emit(value);
                const auto step =
                    emit(Node{.op = Op::REPEAT_STEP, .left = repeat, .right = repeat});
                const auto body = lower(value.left, step);
                const auto prepare =
                    emit(Node{.op = Op::REPEAT_BODY, .left = body, .right = repeat});

                program.instructions[repeat].left = prepare;
                program.instructions[repeat].right = next;

                return emit(Node{.op = Op::REPEAT_ENTER, .left = repeat, .right = repeat});
            }
            case Op::LOOK:
                value.left = lower(value.left, emit(Node{.op = Op::LOOK_END}));
                value.right = next;
                return emit(value);
            case Op::CHARACTER:
            case Op::ANY:
            case Op::CHAR_CLASS:
            case Op::BEGIN:
            case Op::END:
            case Op::WORD_BOUNDARY:
            case Op::BACKREF:
                value.left = next;
                return emit(value);
            case Op::SAVE_BEGIN:
            case Op::SAVE_END:
            case Op::REPEAT_ENTER:
            case Op::REPEAT_BODY:
            case Op::REPEAT_STEP:
            case Op::SIMPLE_REPEAT:
            case Op::LOOK_END:
            case Op::ACCEPT:
                break;
            }
            fail(regex_constants::error_complexity);
        }
    };
};

template <std::size_t P, std::size_t W, class T, customize::RegexChecking C, std::size_t O>
constexpr void swap(FixedRegex<P, W, T, C, O>& lhs,
                    FixedRegex<P, W, T, C, O>& rhs) noexcept(noexcept(lhs.swap(rhs)))
{
    lhs.swap(rhs);
}
namespace fixed_regex_detail
{
template <class T>
inline constexpr bool IS_FIXED_REGEX = false;

template <std::size_t P, std::size_t W, class T, customize::RegexChecking C, std::size_t O>
inline constexpr bool IS_FIXED_REGEX<FixedRegex<P, W, T, C, O>> = true;

template <class T>
concept IsFixedRegex = IS_FIXED_REGEX<T>;
}  // namespace fixed_regex_detail
}  // namespace fixed_containers
