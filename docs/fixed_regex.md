# FixedRegex

Include `fixed_containers/fixed_regex.hpp` for the regex type, traits, algorithms,
results and iterators. With the default traits and checking policy, compilation
and matching use fixed storage and work in C++20 constant expressions.

```cpp
#include "fixed_containers/fixed_regex.hpp"

using fixed_containers::FixedMatchResults;
using fixed_containers::FixedRegex;
using fixed_containers::regex_match;
using fixed_containers::regex_replace;
using fixed_containers::regex_search;

constexpr FixedRegex<32> PART{R"(([A-Z]+)-(\d+))"};
static_assert(regex_match("AB-42", PART));
static_assert(regex_replace<16>("part AB-42", PART, "$2/$1") == "part 42/AB");

constexpr bool found_part()
{
    FixedMatchResults<const char*, 2> matches{};
    return regex_search("part AB-42", matches, PART) &&
           matches.position() == 5 && matches[2] == "42";
}
static_assert(found_part());
```

A default-constructed regex matches nothing. Constructing one with `""`
compiles an empty pattern. Use `assign` to compile another pattern into the same
object. A failed parse leaves the previous expression intact if your checking
policy throws.

## Choosing capacities

`FixedRegex<PatternLength, StackSize, Traits, Checking, Operations>` has one
required template argument.

| Parameter | Default | Meaning |
| --- | --- | --- |
| `PatternLength` | Required | Maximum pattern length in bytes, excluding a terminating null. The maximum number of captures is `PatternLength / 2`. |
| `StackSize` | 1024 | Number of backtracking entries shared by alternatives, capture and repetition history, and lookahead. |
| `Traits` | `FixedRegexTraits` | Character classification, translation and collation. |
| `Checking` | `customize::RegexAbortChecking` | Receives regex errors and aborts by default. |
| `Operations` | 1,000,000 | Execution budget per match or search, shared across candidate positions. Each iterator search gets a new budget. |

Input length is independent of pattern capacity. Repeating a single literal,
dot or character class needs at most one retry entry, even on a long input.
Repeating a group can consume several entries per iteration. Large capacities
increase memory use even for short patterns. Allow stack space for the parser
and its temporary program during compilation, and for the matching workspace
during searches. For example, on a 64-bit GCC build with pointer iterators,
`FixedRegex<256, 4096>` occupies about 74 KiB and its matching workspace about
250 KiB. Iterator type and platform affect these sizes.

## Results, formatting and iteration

- `regex_match` requires a full match. `regex_search` finds the first matching
  position. Both accept iterator pairs. Use a view or a pair of iterators to
  include embedded nulls.
- `FixedMatchResults<Iterator, Captures, StringLength>` reserves an extra slot
  for the whole match at index 0. Size `Captures` for the pattern's
  `mark_count()`. Use the input's const iterator type for a container.
  Submatches, prefixes and suffixes borrow the input. Keep it alive and
  its iterators valid while reading results.
- `str()` and the owning `format()` overload return `FixedString<StringLength>`.
  The default length is 256. `regex_replace<N>` returns `FixedString<N>`, also
  defaulting to 256. These strings use their own capacity checking policy.
  For longer output use the output-iterator overloads of `format` and
  `regex_replace`. Output destinations may allocate independently.
- `FixedRegexIterator{first, last, regex}` yields successive results.
  `FixedRegexTokenIterator{first, last, regex, -1}` yields the text between
  matches. A list of indices selects multiple submatches, up to 16 by default.
  Compare either iterator to `std::default_sentinel`. Keep the regex and input
  alive for the duration of iteration.

## Syntax and errors

The default grammar is ECMAScript, including lazy quantifiers, noncapturing
groups, backreferences and positive and negative lookahead. The other grammar
flags are `basic`, `extended`, `awk`, `grep` and `egrep`. Specify at most one
grammar. The `optimize` hint is accepted. Use `regex_constants` for match and
format flags, including `format_sed`.

Matching operates on 8-bit `char` values. The default `FixedRegexLocale` has
ASCII classification and case folding. Its tables are indexed by unsigned
byte. To customize them, copy `getloc()`, edit the tables and call `imbue()`
before assigning the pattern. Changing the locale invalidates the compiled
expression. Wide characters, multi-byte collating elements and `std::locale`
facets are unsupported. The [conformance notes](../test/libcxx_regex/README.md)
describe differences from standard library implementations.

A custom checking type provides a static `regex_error(code, location)` accepting
`std::regex_constants::error_type` and `fixed_containers::std_transition::source_location`.
It must stop execution or throw. Returning triggers an abort. Pattern or result
capacity errors use `error_space`, exhausted backtracking storage uses
`error_stack`, and exhausting the operation budget uses `error_complexity`.
A valid search with no match simply returns `false`.
