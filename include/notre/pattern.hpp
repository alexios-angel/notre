#ifndef NOTRE__PATTERN__HPP
#define NOTRE__PATTERN__HPP

#include "characters.hpp"

// What the reader makes of the text of a pattern: a tree that lies in plain
// arrays, in which every part has a number. What is inside of a part has a
// smaller number than the part, so that loops can do the work of recursion.

namespace notre::detail {

/// What a part of a pattern is. The numbers a and b of its node say more.
enum class part : unsigned char {
  text,          ///< characters: the first is unit a, and there are b of them
  dot,           ///< any character
  one_of,        ///< a character of set a
  loop,          ///< what is inside, a to b times
  either,        ///< one of the branches inside
  branch,        ///< a row of parts in an either or in a test
  group,         ///< a capture: number a, and unit b begins its name
  atomic,        ///< what is inside, only in the first way that matches
  look,          ///< looks whether what is inside is here
  word_edge,     ///< a word begins or ends here
  subject_begin, ///< \A
  subject_end,   ///< \z
  last_line_end, ///< \Z
  line_begin,    ///< ^
  line_end,      ///< $
  again,         ///< what group a has matched; unit b begins its name
  call,          ///< matches like group a; b as in again
  test,          ///< the first branch if group a is set; b as in again. When
                 ///< a is none, a look before the branches decides
  define,        ///< groups that are there only to be called
  reset,         ///< the match begins here
  callout,       ///< number a, or a name of a units that begins at unit b
  back,          ///< goes a to b characters back, before a look at them
  mode           ///< the letter a has changed the mode of what comes behind
};

/// What else there is to say about a part.
enum trait : unsigned char {
  lazy = 1,       ///< a loop that takes as few rounds as it can
  possessive = 2, ///< a loop that never gives a round back
  negative = 4,   ///< what is inside of a look must not be here
  behind = 8      ///< a look at what comes before
};

/// What the pattern says about how to match a part. The options of the call
/// decide about the rest.
enum mode_bit : unsigned char {
  folds = 1,      ///< upper case is the same as lower case
  keeps_case = 2, ///< it is not
  lines = 4,      ///< ^ and $ find the begin and the end of lines
  no_lines = 8,   ///< they don't
  dot_all = 16,   ///< a dot matches the end of a line
  dot_line = 32   ///< it doesn't
};

/// There is no such number, no name, or no limit.
inline constexpr int none = -1;

/// A part of a pattern, and where to go on.
struct node {
  part kind;
  unsigned char traits;
  unsigned char mode;
  int a;
  int b;
  int first; ///< the first part inside, or ~itself when there is none
  int next;  ///< the part behind it, or ~the part around it when it is the last
};

/// What an item of a set is.
enum class item_kind : unsigned char {
  range,   ///< the characters from low to high
  escape,  ///< \d and its like: low is the class
  posix,   ///< [:digit:] and its like: low is the class
  property ///< \p{...}: unit low begins its name
};

/// A part of a set.
struct set_item {
  item_kind kind;
  bool negative;
  char32_t low;
  char32_t high;
};

/// A set of characters.
struct char_set {
  int first;     ///< its first item
  int count;     ///< how many items it has
  bool negative; ///< it has every character that its items don't have
  bool bare;     ///< it is an escape such as \d, without brackets
};

/// How much of the arrays of a pattern is in use.
struct part_counts {
  int nodes;
  int units;
  int items;
  int sets;
  int groups; ///< without group 0, which is the whole pattern
};

/// The arrays that hold a pattern while it is read.
struct parts {
  node *nodes;
  char32_t *units; ///< the characters of texts and names; a NUL ends a name
  set_item *items;
  char_set *sets;
  int *groups; ///< the node of each group, by its number
  part_counts count;

  constexpr int add_unit(char32_t unit) {
    units[count.units] = unit;
    return count.units++;
  }

  constexpr void add_item(set_item item) { items[count.items++] = item; }

  /// Ends a set that has all items from the first one on.
  constexpr int add_set(int first, bool negative, bool bare) {
    sets[count.sets] = {first, count.items - first, negative, bare};
    return count.sets++;
  }
};

} // namespace notre::detail

#endif
