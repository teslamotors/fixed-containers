#pragma once

#include "fixed_containers/fixed_match_results.hpp"
#include "fixed_containers/fixed_regex_type.hpp"

#include <algorithm>
#include <array>
#include <concepts>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <regex>
#include <string_view>
#include <type_traits>
#include <variant>

namespace fixed_containers::fixed_regex_detail
{
enum class MatchMode : unsigned char
{
    FULL,
    SEARCH
};

// Cursor offsets are relative to the current candidate. POSIX leftmost-longest
// comparisons must not walk the input again for every alternative on a list.
template <class Regex, std::bidirectional_iterator It>
struct Machine
{
    struct Cursor
    {
        It it{};
        std::size_t offset = 0;

        constexpr void advance()
        {
            std::ranges::advance(it, 1);
            ++offset;
        }
        constexpr void retreat()
        {
            std::ranges::advance(it, -1);
            --offset;
        }
    };

    struct Capture
    {
        Cursor first{};
        Cursor second{};
        bool matched = false;

        [[nodiscard]] constexpr std::size_t length() const
        {
            return matched ? second.offset - first.offset : 0;
        }
    };

    struct RepeatState
    {
        std::size_t count = 0;
        std::size_t offset = 0;
    };

    // A single stack preserves the order of choices and the state changes to undo
    // before resuming each choice. Lookahead inserts a boundary in that stack.
    struct Choice
    {
        std::size_t target = 0;
        Cursor position{};
    };
    struct CaptureUndo
    {
        std::size_t index;
        Capture previous;
    };
    struct RepeatUndo
    {
        std::size_t index;
        RepeatState previous;
    };
    struct SimpleRetry
    {
        std::size_t instruction;
        Cursor position;
        std::size_t count;
        std::size_t minimum_end;
    };
    struct Assertion
    {
        std::size_t target;
        Cursor position;
        std::size_t parent;
        bool negative;
    };
    using Frame = std::variant<Choice, CaptureUndo, RepeatUndo, SimpleRetry, Assertion>;

    const typename Regex::Program& program;
    const typename Regex::traits_type& traits;
    It first;
    It last;
    regex_constants::match_flag_type flags;
    MatchMode mode;
    std::array<Capture, Regex::static_max_captures() + 1> captures{};
    std::array<Capture, Regex::static_max_captures() + 1> best{};
    std::array<RepeatState, Regex::PROGRAM_CAPACITY> repeats{};
    std::array<Frame, Regex::static_max_stack_size()> stack{};
    std::size_t stack_size = 0;
    std::size_t assertion = NONE;
    std::size_t operations = 0;
    std::size_t pc = 0;
    Cursor current{};
    bool found = false;

    constexpr Machine(const Regex& regex,
                      It begin,
                      It end,
                      regex_constants::match_flag_type match_flags,
                      MatchMode match_mode)
      : program{regex.program()}
      , traits{regex.traits()}
      , first{begin}
      , last{end}
      , flags{match_flags}
      , mode{match_mode}
    {
    }

    [[nodiscard]] constexpr char translated(char character) const
    {
        return program.translated(character, traits);
    }

    constexpr void tick()
    {
        if (operations == Regex::static_max_operations())
        {
            Regex::fail(regex_constants::error_complexity);
        }
        ++operations;
    }

    [[nodiscard]] constexpr bool has_flag(regex_constants::match_flag_type flag) const
    {
        return (flags & flag) != regex_constants::match_default;
    }

    constexpr void push(const Frame& frame)
    {
        if (stack_size == stack.size())
        {
            Regex::fail(regex_constants::error_stack);
        }

        stack[stack_size++] = frame;
    }

    constexpr void save_capture(std::size_t index, const Capture& value)
    {
        push(CaptureUndo{index, captures[index]});
        captures[index] = value;
    }

    constexpr void save_repeat(std::size_t index, RepeatState value)
    {
        push(RepeatUndo{index, repeats[index]});
        repeats[index] = value;
    }

    constexpr void undo(const Frame& frame)
    {
        if (const auto* capture = std::get_if<CaptureUndo>(&frame))
        {
            captures[capture->index] = capture->previous;
        }
        else if (const auto* repeat = std::get_if<RepeatUndo>(&frame))
        {
            repeats[repeat->index] = repeat->previous;
        }
    }

    constexpr bool retry_simple_repeat(SimpleRetry retry)
    {
        const auto& instruction = program.instructions[retry.instruction];
        current = retry.position;
        if (instruction.lazy)
        {
            if (!matches_atom(program.instructions[instruction.right]))
            {
                return false;
            }
            current.advance();
            ++retry.count;
        }
        else
        {
            current.retreat();
        }
        if (instruction.lazy ? retry.count < instruction.maximum
                             : current.offset > retry.minimum_end)
        {
            retry.position = current;
            push(retry);
        }
        pc = instruction.left;
        return true;
    }

    constexpr bool backtrack()
    {
        while (stack_size != 0)
        {
            tick();
            const auto& frame = stack[--stack_size];
            if (const auto* choice = std::get_if<Choice>(&frame))
            {
                pc = choice->target;
                current = choice->position;
                return true;
            }
            if (const auto* retry = std::get_if<SimpleRetry>(&frame))
            {
                if (retry_simple_repeat(*retry))
                {
                    return true;
                }
                continue;
            }
            if (const auto* look = std::get_if<Assertion>(&frame))
            {
                current = look->position;
                assertion = look->parent;
                if (look->negative)
                {
                    pc = look->target;
                    return true;
                }
                continue;
            }
            undo(frame);
        }
        return false;
    }

    constexpr bool finish_assertion()
    {
        const auto boundary = assertion;
        const auto frame = std::get<Assertion>(stack[boundary]);

        if (frame.negative)
        {
            while (stack_size > boundary + 1)
            {
                undo(stack[--stack_size]);
            }
            stack_size = boundary;
        }
        else
        {
            // Lookahead is atomic. Keep undo records for outer backtracking,
            // but discard every choice made inside the successful assertion.
            auto write = boundary;
            for (auto read = boundary + 1; read < stack_size; ++read)
            {
                if (std::holds_alternative<CaptureUndo>(stack[read]) ||
                    std::holds_alternative<RepeatUndo>(stack[read]))
                {
                    stack[write++] = stack[read];
                }
            }
            stack_size = write;
        }

        assertion = frame.parent;
        current = frame.position;
        pc = frame.target;

        return !frame.negative;
    }

    [[nodiscard]] static constexpr bool line_end(char character)
    {
        return character == '\n' || character == '\r';
    }

    [[nodiscard]] constexpr bool matches_atom(const Node& atom) const
    {
        if (current.it == last)
        {
            return false;
        }

        if (atom.op == Op::CHARACTER)
        {
            return translated(*current.it) == translated(static_cast<char>(atom.right));
        }

        if (atom.op == Op::ANY)
        {
            return program.ecma() ? !line_end(*current.it) : *current.it != '\0';
        }

        return program.classes[atom.right].test(static_cast<unsigned char>(*current.it));
    }

    constexpr bool simple_repeat(const Node& instruction)
    {
        const auto& atom = program.instructions[instruction.right];
        std::size_t count = 0;

        while (count < instruction.minimum)
        {
            tick();

            if (!matches_atom(atom))
            {
                return false;
            }

            current.advance();
            ++count;
        }

        const auto minimum_end = current.offset;
        if (!instruction.lazy)
        {
            while (count < instruction.maximum && matches_atom(atom))
            {
                tick();
                current.advance();
                ++count;
            }
        }

        if (instruction.lazy ? count < instruction.maximum : count > instruction.minimum)
        {
            push(SimpleRetry{pc, current, count, minimum_end});
        }

        return true;
    }

    [[nodiscard]] constexpr bool at_begin() const
    {
        if (current.it == first && !has_flag(regex_constants::match_prev_avail))
        {
            return !has_flag(regex_constants::match_not_bol);
        }

        if (!program.ecma() || !program.has(Regex::multiline))
        {
            return false;
        }

        return line_end(*std::ranges::prev(current.it));
    }

    [[nodiscard]] constexpr bool at_end() const
    {
        if (current.it == last)
        {
            return !has_flag(regex_constants::match_not_eol);
        }
        return program.ecma() && program.has(Regex::multiline) && line_end(*current.it);
    }

    [[nodiscard]] constexpr bool word(char character) const
    {
        constexpr std::string_view NAME = "w";
        return traits.isctype(character, traits.lookup_classname(NAME.begin(), NAME.end(), false));
    }

    [[nodiscard]] constexpr bool boundary() const
    {
        if (current.it == first && !has_flag(regex_constants::match_prev_avail) &&
            has_flag(regex_constants::match_not_bow))
        {
            return false;
        }

        if (current.it == last && has_flag(regex_constants::match_not_eow))
        {
            return false;
        }

        bool previous_word = false;
        if (current.it != first || has_flag(regex_constants::match_prev_avail))
        {
            previous_word = word(*std::ranges::prev(current.it));
        }

        return previous_word != (current.it != last && word(*current.it));
    }

    constexpr bool backreference(std::size_t group)
    {
        const auto& capture = captures[group];
        if (!capture.matched)
        {
            return program.ecma();
        }

        for (auto it = capture.first.it; it != capture.second.it; std::ranges::advance(it, 1))
        {
            tick();

            if (current.it == last || translated(*it) != translated(*current.it))
            {
                return false;
            }

            current.advance();
        }

        return true;
    }

    [[nodiscard]] constexpr bool preferable() const
    {
        if (!found || current.offset != best[0].length())
        {
            return !found || current.offset > best[0].length();
        }

        // POSIX subexpression priority: earlier subexpressions take precedence.
        for (std::size_t i = 1; i <= program.captures; ++i)
        {
            if (captures[i].matched != best[i].matched)
            {
                return captures[i].matched;
            }

            const auto capture_length = captures[i].length();
            const auto best_capture_length = best[i].length();
            if (capture_length != best_capture_length)
            {
                return capture_length > best_capture_length;
            }
        }

        return false;
    }

    constexpr bool run(It candidate)
    {
        current = {candidate};
        pc = program.entry;
        stack_size = 0;
        assertion = NONE;
        found = false;

        std::fill_n(captures.begin(), program.captures + 1, Capture{{last}, {last}, false});

        while (true)
        {
            tick();

            const auto& instruction = program.instructions[pc];
            bool success = true;

            switch (instruction.op)
            {
            case Op::CHARACTER:
            case Op::ANY:
            case Op::CHAR_CLASS:
                success = matches_atom(instruction);
                if (success)
                {
                    current.advance();
                }
                break;
            case Op::SIMPLE_REPEAT:
                success = simple_repeat(instruction);
                break;
            case Op::BEGIN:
                success = at_begin();
                break;
            case Op::END:
                success = at_end();
                break;
            case Op::WORD_BOUNDARY:
                success = boundary() != instruction.negative;
                break;
            case Op::BACKREF:
                success = backreference(instruction.right);
                break;
            case Op::ALTERNATE:
                push(Choice{.target = instruction.right, .position = current});
                break;
            case Op::SAVE_BEGIN:
                save_capture(instruction.right, {current, {last}, false});
                break;
            case Op::SAVE_END:
                save_capture(instruction.right, {captures[instruction.right].first, current, true});
                break;
            case Op::REPEAT_ENTER:
                save_repeat(instruction.right, {0, current.offset});
                break;
            case Op::REPEAT_BODY:
            {
                const auto index = instruction.right;
                save_repeat(index, {repeats[index].count, current.offset});

                if (program.ecma())
                {
                    const auto& repeat = program.instructions[index];
                    for (auto group = repeat.capture_begin; group < repeat.capture_end; ++group)
                    {
                        save_capture(group, {{last}, {last}, false});
                    }
                }

                break;
            }
            case Op::REPEAT_STEP:
            {
                const auto index = instruction.right;
                const auto repeat = repeats[index];
                const auto minimum = program.instructions[index].minimum;

                success =
                    !program.ecma() || current.offset != repeat.offset || repeat.count < minimum;
                if (success)
                {
                    save_repeat(index, {repeat.count + 1, repeat.offset});
                }

                break;
            }
            case Op::REPEAT:
            {
                const auto count = repeats[pc].count;
                if (count == instruction.maximum ||
                    (!program.ecma() && count != 0 && count >= instruction.minimum &&
                     current.offset == repeats[pc].offset))
                {
                    pc = instruction.right;
                    continue;
                }
                if (count >= instruction.minimum)
                {
                    push(Choice{.target = instruction.lazy ? instruction.left : instruction.right,
                                .position = current});
                    if (instruction.lazy)
                    {
                        pc = instruction.right;
                        continue;
                    }
                }
                break;
            }
            case Op::LOOK:
            {
                const auto parent = assertion;
                assertion = stack_size;
                push(Assertion{instruction.right, current, parent, instruction.negative});
                break;
            }
            case Op::LOOK_END:
                if (finish_assertion())
                {
                    continue;
                }
                success = false;
                break;
            case Op::ACCEPT:
                if ((mode == MatchMode::SEARCH || current.it == last) &&
                    (!has_flag(regex_constants::match_not_null) || current.it != candidate))
                {
                    if (preferable())
                    {
                        captures[0] = {{candidate}, current, true};
                        std::copy_n(captures.begin(), program.captures + 1, best.begin());
                        found = true;
                    }

                    if (program.ecma() || has_flag(regex_constants::match_any))
                    {
                        return true;
                    }
                }

                success = false;
                break;
            case Op::EMPTY:
            case Op::CONCAT:
            case Op::GROUP:
                Regex::fail(regex_constants::error_complexity);
            }

            if (success)
            {
                pc = instruction.left;
            }
            else if (!backtrack())
            {
                return found;
            }
        }
    }

    constexpr bool search()
    {
        if (program.entry == NONE)
        {
            return false;
        }
        auto candidate = first;
        while (!run(candidate))
        {
            if (mode == MatchMode::FULL || has_flag(regex_constants::match_continuous) ||
                candidate == last)
            {
                return false;
            }
            std::ranges::advance(candidate, 1);
        }
        return true;
    }

    template <std::size_t C, std::size_t S>
    constexpr bool search(FixedMatchResults<It, C, S>& result)
    {
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_begin_ = first;
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_size_ = 0;
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_ready_ = true;
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_unmatched_ = {last, last, false};
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_prefix_ = {last, last, false};
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_suffix_ = {last, last, false};

        if (program.captures > C)
        {
            Regex::fail(regex_constants::error_space);
        }
        if (!search())
        {
            return false;
        }

        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_size_ =
            static_cast<std::size_t>(program.captures) + 1;
        for (std::size_t i = 0; i < result.size(); ++i)
        {
            result.IMPLEMENTATION_DETAIL_DO_NOT_USE_matches_[i] = {
                best[i].first.it, best[i].second.it, best[i].matched};
        }
        const auto& match = result[0];
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_prefix_ = {
            first, match.first, first != match.first};
        result.IMPLEMENTATION_DETAIL_DO_NOT_USE_suffix_ = {
            match.second, last, match.second != last};
        return true;
    }
};

// match_prev_avail permits reading the byte just before the view. Checked
// string_view iterators cannot step before begin(), even for a valid suffix.
[[nodiscard]] constexpr std::ranges::subrange<const char*> input_range(std::string_view input)
{
    const char* first = input.data() == nullptr ? "" : input.data();
    return {first, std::next(first, static_cast<std::ptrdiff_t>(input.size()))};
}

template <class Range, class It>
concept MatchRange = std::is_class_v<Range> && requires(const Range& range) {
    { std::ranges::begin(range) } -> std::same_as<It>;
    { std::ranges::end(range) } -> std::same_as<It>;
};
}  // namespace fixed_containers::fixed_regex_detail

namespace fixed_containers
{
template <std::bidirectional_iterator It,
          std::size_t C,
          std::size_t S,
          fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_match(It first,
                           It last,
                           FixedMatchResults<It, C, S>& result,
                           const Regex& regex,
                           regex_constants::match_flag_type flags = regex_constants::match_default)
{
    fixed_regex_detail::Machine machine{
        regex, first, last, flags, fixed_regex_detail::MatchMode::FULL};
    return machine.search(result);
}
template <std::bidirectional_iterator It,
          std::size_t C,
          std::size_t S,
          fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_search(It first,
                            It last,
                            FixedMatchResults<It, C, S>& result,
                            const Regex& regex,
                            regex_constants::match_flag_type flags = regex_constants::match_default)
{
    fixed_regex_detail::Machine machine{
        regex, first, last, flags, fixed_regex_detail::MatchMode::SEARCH};
    return machine.search(result);
}
template <std::bidirectional_iterator It, fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_match(It first,
                           It last,
                           const Regex& regex,
                           regex_constants::match_flag_type flags = regex_constants::match_default)
{
    fixed_regex_detail::Machine machine{
        regex, first, last, flags, fixed_regex_detail::MatchMode::FULL};
    return machine.search();
}
template <std::bidirectional_iterator It, fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_search(It first,
                            It last,
                            const Regex& regex,
                            regex_constants::match_flag_type flags = regex_constants::match_default)
{
    fixed_regex_detail::Machine machine{
        regex, first, last, flags, fixed_regex_detail::MatchMode::SEARCH};
    return machine.search();
}

// String views also accept FixedString and std::string inputs without copying.
template <fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_match(std::string_view input,
                           const Regex& regex,
                           regex_constants::match_flag_type flags = regex_constants::match_default)
{
    const auto [first, last] = fixed_regex_detail::input_range(input);
    return fixed_containers::regex_match(first, last, regex, flags);
}
template <fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_search(std::string_view input,
                            const Regex& regex,
                            regex_constants::match_flag_type flags = regex_constants::match_default)
{
    const auto [first, last] = fixed_regex_detail::input_range(input);
    return fixed_containers::regex_search(first, last, regex, flags);
}
template <std::size_t C, std::size_t S, fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_match(const char* input,
                           FixedMatchResults<const char*, C, S>& result,
                           const Regex& regex,
                           regex_constants::match_flag_type flags = regex_constants::match_default)
{
    return fixed_containers::regex_match(
        input,
        std::next(input, static_cast<std::ptrdiff_t>(Regex::traits_type::length(input))),
        result,
        regex,
        flags);
}
template <std::size_t C, std::size_t S, fixed_regex_detail::IsFixedRegex Regex>
constexpr bool regex_search(const char* input,
                            FixedMatchResults<const char*, C, S>& result,
                            const Regex& regex,
                            regex_constants::match_flag_type flags = regex_constants::match_default)
{
    return fixed_containers::regex_search(
        input,
        std::next(input, static_cast<std::ptrdiff_t>(Regex::traits_type::length(input))),
        result,
        regex,
        flags);
}
template <class Range,
          std::bidirectional_iterator It,
          std::size_t C,
          std::size_t S,
          fixed_regex_detail::IsFixedRegex Regex>
    requires fixed_regex_detail::MatchRange<Range, It>
constexpr bool regex_match(const Range& input,
                           FixedMatchResults<It, C, S>& result,
                           const Regex& regex,
                           regex_constants::match_flag_type flags = regex_constants::match_default)
{
    return fixed_containers::regex_match(
        std::ranges::begin(input), std::ranges::end(input), result, regex, flags);
}
template <class Range,
          std::bidirectional_iterator It,
          std::size_t C,
          std::size_t S,
          fixed_regex_detail::IsFixedRegex Regex>
    requires fixed_regex_detail::MatchRange<Range, It>
constexpr bool regex_search(const Range& input,
                            FixedMatchResults<It, C, S>& result,
                            const Regex& regex,
                            regex_constants::match_flag_type flags = regex_constants::match_default)
{
    return fixed_containers::regex_search(
        std::ranges::begin(input), std::ranges::end(input), result, regex, flags);
}
template <class Range,
          std::bidirectional_iterator It,
          std::size_t C,
          std::size_t S,
          fixed_regex_detail::IsFixedRegex Regex>
    requires fixed_regex_detail::MatchRange<Range, It> &&
                 (!std::ranges::borrowed_range<const Range>)
bool regex_match(const Range&&,
                 FixedMatchResults<It, C, S>&,
                 const Regex&,
                 regex_constants::match_flag_type = regex_constants::match_default) = delete;
template <class Range,
          std::bidirectional_iterator It,
          std::size_t C,
          std::size_t S,
          fixed_regex_detail::IsFixedRegex Regex>
    requires fixed_regex_detail::MatchRange<Range, It> &&
                 (!std::ranges::borrowed_range<const Range>)
bool regex_search(const Range&&,
                  FixedMatchResults<It, C, S>&,
                  const Regex&,
                  regex_constants::match_flag_type = regex_constants::match_default) = delete;
}  // namespace fixed_containers
