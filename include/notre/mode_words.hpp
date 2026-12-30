#ifndef NOTRE_MODE_WORDS_HPP
#define NOTRE_MODE_WORDS_HPP

#include "pattern.hpp"

// The options that a pattern can switch on and off, as in (?i) and (?i:...).

namespace notre::detail {

/// What options change beyond the bits of mode_bit. No part has to know it.
enum reader_mode : unsigned short {
  plain_groups = 0x100, ///< (...) has no number, as if it were (?:...)
  takes_few = 0x200,    ///< a+ is lazy, and a+? isn't
  spaced = 0x400,       ///< white space stands for nothing, and # for a comment
  spaced_sets = 0x800,  ///< blanks in sets stand for nothing, too
};

/// An option: what it switches on, and what that switches off. Behind a - it is
/// the other way round.
struct mode_word {
  const char *word;
  unsigned short on;
  unsigned short off;
};

/// A longer word has to come before one that it begins with. Those from aD on
/// change nothing here: classes such as \d know only ASCII, for (?i) no letter
/// of ASCII is the same as one beyond, and no two groups can have one name.
inline constexpr mode_word mode_words[]{
    {"i", folds, keeps_case},
    {"m", lines, no_lines},
    {"s", dot_all, dot_line},
    {"n", plain_groups, 0},
    {"U", takes_few, 0},
    {"xx", spaced | spaced_sets, 0},
    {"x", spaced, spaced_sets},
    {"aD", 0, 0},
    {"aP", 0, 0},
    {"aS", 0, 0},
    {"aT", 0, 0},
    {"aW", 0, 0},
    {"a", 0, 0},
    {"r", 0, 0},
    {"J", 0, 0},
};

} // namespace notre::detail

#endif
