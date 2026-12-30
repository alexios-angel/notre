#ifndef NOTRE_PATTERN_HPP
#define NOTRE_PATTERN_HPP

#include "../unicode-db/unicode_interface.hpp"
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
  cluster,       ///< \X: what people take for one character
  loop,          ///< what is inside, a to b times
  either,        ///< one of the branches inside
  branch,        ///< a row of parts in part a, which is an either or a test
  group,         ///< a capture: number a, and unit b begins its name
  atomic,        ///< what is inside, only in the first way that matches
  look,          ///< looks whether what is inside is here. When a isn't none,
                 ///< this decides for test a
  word_edge,     ///< a word begins or ends here. Its characters are in set a,
                 ///< or they are those of \w when a is none
  subject_begin, ///< \A
  subject_end,   ///< \z
  search_begin,  ///< \G
  last_line_end, ///< \Z
  line_begin,    ///< ^
  line_end,      ///< $
  again,         ///< what group a has matched
  call,          ///< matches like group a, which is part b. The whole pattern
                 ///< is group 0
  test,          ///< the first branch if group a is set. When a is none, a look
                 ///< before the branches decides
  define,        ///< groups that are there only to be called
  reset,         ///< the match begins here
  callout,       ///< number a, or a name of a units that begins at unit b
  back,          ///< goes a to b characters back, the longest way first
  mode,          ///< the option with the letter a is on from here on, or off
                 ///< if that is the letter -a
};

/// What else there is to say about a part.
enum trait : unsigned char {
  lazy = 1,       ///< a loop that takes as few rounds as it can
  possessive = 2, ///< a loop that never gives a round back
  negative = 4,   ///< what is inside of a look must not be here
  behind = 8,     ///< a look at what comes before
  simple = 16,    ///< a loop over one part that is always one character
  filled = 32,    ///< a loop that takes no empty round, as CTRE's types want it
  by_name = 64,   ///< the pattern names the group, and not its number
  in_call = 128,  ///< a test asks whether group a is being called, or with 0
                  ///< whether any group is
};

/// What the pattern says about how to match a part. The options of the call
/// decide about the rest.
enum mode_bit : unsigned char {
  folds = 1,      ///< upper case is the same as lower case
  keeps_case = 2, ///< it is not
  lines = 4,      ///< ^ and $ find the begin and the end of lines
  no_lines = 8,   ///< they don't
  dot_all = 16,   ///< a dot matches the end of a line
  dot_line = 32,  ///< it doesn't
  all_cases = 64, ///< not only letters of ASCII have two cases. The subject
                  ///< decides that, and never the pattern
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
  int first; ///< the first part inside, or itself marked when there is none
  int next;  ///< the part behind it, or the one around it marked, if it is the
             ///< last

  // Templates ask with these. In each instance of a template, compilers try all
  // operators that there are for two enumerators, and that takes them long.

  constexpr bool is(part which) const { return kind == which; }
  constexpr bool has(trait which) const { return (traits & which) != 0; }
};

/// Whether the mode of a part has a bit. The mode of the call decides when
/// the part says nothing.
constexpr bool has_mode(const node &me, unsigned char given, int on, int off) {
  return ((me.mode & (on | off)) != 0 ? me.mode & on : given & on) != 0;
}

/// How much the case of letters matters in a part, as is_same() wants it.
constexpr unsigned char cases_of(const node &me, unsigned char given) {
  return has_mode(me, given, folds, keeps_case)
             ? static_cast<unsigned char>(folds | (given & all_cases))
             : static_cast<unsigned char>(0);
}

/// The part with the smallest number inside of a part. All from there on are
/// inside, too.
constexpr int first_inside(const node *nodes, int part) {
  while (nodes[part].first >= 0) {
    part = nodes[part].first;
  }
  return part;
}

/// A number with a mark, which is below zero. Marking it again takes the mark
/// away. What it means depends on the place: node::next has it on the part
/// whose end comes next.
constexpr int marked(int number) { return -1 - number; }

/// The part around a part. For the whole pattern that is itself.
constexpr int part_around(const node *nodes, int part) {
  while (nodes[part].next >= 0) {
    part = nodes[part].next;
  }
  return marked(nodes[part].next);
}

/// What an item of a set is.
enum class item_kind : unsigned char {
  range,    ///< the characters from low to high
  escape,   ///< \d and its like: low is the class
  posix,    ///< [:digit:] and its like: low is the class
  property, ///< \p{...}: unit low begins its name, high is its place in the
            ///< text, and has() knows it
  type,     ///< a type that somebody wrote, and has() knows it
};

/// A part of a set.
struct set_item {
  item_kind kind;
  bool negative; ///< it has every other character, as \N in a set does
  char32_t low;
  char32_t high;
  bool (*has)(char32_t c, bool folds) = nullptr;
};

/// A set of characters.
struct char_set {
  int first;     ///< its first item
  int count;     ///< how many items it has
  bool negative; ///< it has every character that its items don't have
  bool bare;     ///< it is an escape such as \d, without brackets
};

/// The bit of a kind of parts in a set of them.
constexpr unsigned bit_of(part kind) {
  return 1U << static_cast<unsigned>(kind);
}

/// How much of the arrays of a pattern is in use.
struct part_counts {
  int nodes;
  int units;
  int items;
  int sets;
  int groups;             ///< without group 0, which is the whole pattern
  int properties;         ///< how many of the items are properties
  unsigned kinds;         ///< bit k is set when there is a part of kind k
  bool goes_beyond_ascii; ///< whether a character or a range does

  constexpr bool has(part kind) const { return (kinds & bit_of(kind)) != 0; }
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
    count.goes_beyond_ascii = count.goes_beyond_ascii || unit > 127;
    return count.units++;
  }

  constexpr void add_item(set_item item) {
    items[count.items++] = item;
    count.properties += item.kind == item_kind::property ? 1 : 0;
    count.goes_beyond_ascii =
        count.goes_beyond_ascii ||
        (item.kind == item_kind::range && item.high > 127);
  }

  /// Ends a set that has all items from the first one on.
  constexpr int add_set(int first, bool negative, bool bare) {
    sets[count.sets] = {first, count.items - first, negative, bare};
    return count.sets++;
  }
};

/// Knows which characters are together in a cluster.
using cluster_rule = bool(uni::detail::cluster &now, char32_t c);

/// A pattern that is ready to be matched. The last part is the whole of it.
struct program {
  const node *nodes;
  const char32_t *units;
  const set_item *items;
  const char_set *sets;
  part_counts count;
  cluster_rule *joins = nullptr; ///< only a pattern with \X has it
};

} // namespace notre::detail

#endif
