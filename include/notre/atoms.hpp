#ifndef NOTRE_ATOMS_HPP
#define NOTRE_ATOMS_HPP

#include "atoms_characters.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#endif

// The parts of a pattern as types. A pattern can be written as such a type,
// too: regular_expression<sequence<character<'a'>, star<any>>> is the same as
// a.*

namespace notre {

/// Any character: .
struct any {};

/// What people take for one character, such as a letter with its accents: \X
struct grapheme_cluster {};

/// Some characters in a row: abc
template <auto... Str> struct string {};

/// Nothing, which matches everywhere.
struct empty {};

/// Never matches.
struct reject {};

/// All of its parts in a row: ab*c
template <typename... Content> struct sequence {};

/// The first of its parts with which the rest matches, too: a|b
template <typename... Opts> struct select {};

// Loops. When b is 0, there is no limit.

/// From a to b times. The most come first: x{a,b}
template <size_t a, size_t b, typename... Content> struct repeat {};
/// At least once: x+
template <typename... Content> using plus = repeat<1, 0, Content...>;
/// Any number of times: x*
template <typename... Content> using star = repeat<0, 0, Content...>;
/// Once or not at all: x?
template <typename... Content> using optional = repeat<0, 1, Content...>;

/// From a to b times. The fewest come first: x{a,b}?
template <size_t a, size_t b, typename... Content> struct lazy_repeat {};
/// At least once, but no more than has to be: x+?
template <typename... Content> using lazy_plus = lazy_repeat<1, 0, Content...>;
/// Any number of times, but no more than has to be: x*?
template <typename... Content> using lazy_star = lazy_repeat<0, 0, Content...>;
/// Not at all, or once if it has to be: x??
template <typename... Content>
using lazy_optional = lazy_repeat<0, 1, Content...>;

/// From a to b times, as often as it matches: x{a,b}+
template <size_t a, size_t b, typename... Content> struct possessive_repeat {};
/// At least once, and as often as it matches: x++
template <typename... Content>
using possessive_plus = possessive_repeat<1, 0, Content...>;
/// As often as it matches: x*+
template <typename... Content>
using possessive_star = possessive_repeat<0, 0, Content...>;
/// Once if it matches: x?+
template <typename... Content>
using possessive_optional = possessive_repeat<0, 1, Content...>;

// Groups

/// The group with a number: (x)
template <size_t Index, typename... Content> struct capture {};
/// The same with a name: (?<name>x)
template <size_t Index, typename Name, typename... Content>
struct capture_with_name {};

/// The text once more that a group has matched: \1
template <size_t Index> struct back_reference {};
/// The same for a name: \k<name>
template <typename Name> struct back_reference_with_name {};

/// Whatever a group can match, as if it stood here: (?1)
template <size_t Index> struct subroutine_call {};
/// The same for a name: (?&name)
template <typename Name> struct subroutine_call_with_name {};

/// Yes when a group is part of the match, and else No: (?(1)yes|no)
template <size_t Index, typename Yes, typename No> struct condition_capture {};
/// The same for a name: (?(<name>)yes|no)
template <typename Name, typename Yes, typename No>
struct condition_capture_with_name {};

/// Yes while a group is being called, and else No: (?(R1)yes|no). With the
/// number 0 it is about all groups: (?(R)yes|no)
template <size_t Index, typename Yes, typename No> struct condition_call {};

/// Groups that are only there to be called: (?(DEFINE)x)
template <typename... Content> struct define_group {};

/// Once this has matched, no other way to match it is tried: (?>x)
template <typename... Content> struct atomic_group {};

// Looks at what is around a place. They take no characters. A look at what
// comes before has its parts in reverse.

/// (?=x)
template <typename... Content> struct lookahead_positive {};
/// (?!x)
template <typename... Content> struct lookahead_negative {};
/// (?<=x)
template <typename... Content> struct lookbehind_positive {};
/// (?<!x)
template <typename... Content> struct lookbehind_negative {};

/// A character that Content has is on one side only: \b
template <typename... Content> struct boundary {};
/// It is on both sides or on none: \B
template <typename... Content> struct not_boundary {};

using word_boundary = boundary<word_chars>;
using not_word_boundary = not_boundary<word_chars>;

/// The begin of the subject: \A
struct assert_subject_begin {};
/// The end of the subject: \z
struct assert_subject_end {};
/// The end of the subject, or the line end that is its last character: \Z
struct assert_subject_end_line {};
/// Where the search begins, which may be behind the match before: \G
struct assert_search_begin {};
/// The begin of the subject, or of a line with multiline: ^
struct assert_line_begin {};
/// The end of the subject, or of a line with multiline: $
struct assert_line_end {};

// Commands

/// The match that is given begins here: \K
struct match_point_reset {};

/// Changes an option up to the end of the group: (?i)
template <typename Mode> struct mode_switch {};

/// Calls what with_callouts has for a number: (?C1)
template <size_t Number> struct callout_numbered {};
/// Calls what with_callouts has for a name: (?C"name")
template <typename Name> struct callout_named {};

} // namespace notre

#endif
