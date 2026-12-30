#ifndef NOTRE_BUILDER_HPP
#define NOTRE_BUILDER_HPP

#include "pattern.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <climits>
#endif

// Puts the parts of a pattern together. The parts come from left to right,
// and groups begin and end around them. A stack of open groups takes the
// place of recursion, so no pattern can nest too deeply.

namespace notre::detail {

/// Some parts in a row: the numbers of the first and the last one.
struct row {
  int first;
  int last;
};

inline constexpr row empty_row{none, none};

constexpr bool is_same_name(const char32_t *one, const char32_t *other) {
  while (*one == *other && *one != U'\0') {
    ++one;
    ++other;
  }
  return *one == *other;
}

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

/// A part that names a group, which may come later.
struct reference {
  int node;
  int at; ///< where it is in the text
};

/// The name of a group.
struct known_name {
  int text;   ///< the unit where it begins
  int number; ///< of the group, or 0 when there is no name here
};

/// Whether a part only asks something about its place, so that it makes no
/// sense to repeat it.
constexpr bool is_about_place(part kind) {
  constexpr unsigned places =
      bit_of(part::word_edge) | bit_of(part::subject_begin) |
      bit_of(part::subject_end) | bit_of(part::search_begin) |
      bit_of(part::last_line_end) | bit_of(part::line_begin) |
      bit_of(part::line_end) | bit_of(part::reset) | bit_of(part::callout);
  return (places & bit_of(kind)) != 0;
}

/// Stands for a group that can't exist.
inline constexpr int no_group = INT_MAX;

/// A group whose end hasn't come yet. For (?|...), a is the number of the last
/// group before it, and b the largest number that a group in it has.
struct open_group {
  part kind; ///< branch when it only groups, as in (?:...)
  unsigned char traits;
  unsigned short mode; ///< the mode of what is around it
  int a;
  int b;
  int at;       ///< where it begins in the text
  int bars;     ///< how many | it has
  row branches; ///< the branches before the last |
  row done;     ///< the parts behind that, without the last one
  row last;     ///< the last part, which a quantifier would repeat

  /// Whether this is a condition that needs a look to decide.
  constexpr bool waits_for_look() const {
    return kind == part::test && a == none && b == none &&
           branches.first == none;
  }
};

struct builder : parts {
  open_group *open;
  reference *references;
  known_name *names; ///< see find_name()
  int reference_count;
  int most_names;
  int newest; ///< the number of the group that began last
  int depth;
  int looks;            ///< how many of the open groups are looks
  bool goes_back;       ///< the pattern looks at what comes before
  bool backwards;       ///< the parts come from right to left
  bool fills;           ///< loops take no empty round
  bool ends_with_group; ///< the last part was in (?:...), so it can be any row
  bool ends_with_text;  ///< the last part is a text that can go on
  unsigned short mode;  ///< what (?i) and its like have changed

  constexpr open_group &top() const { return open[depth - 1]; }

  /// Makes a part and gives its number.
  constexpr int make(part kind, int a = none, int b = none, int traits = 0) {
    const int me = count.nodes++;
    const int end = marked(me);
    count.kinds |= bit_of(kind);
    nodes[me] = {
        kind,
        static_cast<unsigned char>(traits),
        static_cast<unsigned char>(mode),
        a,
        b,
        end,
        end,
    };
    return me;
  }

  /// Makes a part that has a row inside.
  constexpr int enclose(row inside, part kind, int a = none, int b = none,
                        int traits = 0) {
    const int me = make(kind, a, b, traits);
    if (inside.first != none) {
      nodes[me].first = inside.first;
      nodes[inside.last].next = marked(me);
    }
    return me;
  }

  /// Puts a row behind another one.
  constexpr void append(row &all, const row &more) {
    if (more.first == none) {
      return;
    }
    if (all.first == none) {
      all.first = more.first;
    } else {
      nodes[all.last].next = more.first;
    }
    all.last = more.last;
  }

  /// Adds some parts, of which the next quantifier repeats all.
  constexpr void add(row some) {
    settle();
    top().last = some;
    ends_with_group = true;
  }

  constexpr void add(int one) { add(row{one, one}); }

  /// Makes a part and adds it. What comes before it is settled first, because
  /// a text can only take in the newest part.
  constexpr void add(part kind, int a = none, int b = none, int traits = 0) {
    settle();
    const int me = make(kind, a, b, traits);
    top().last = {me, me};
    ends_with_group = false;
  }

  /// Adds a part that no quantifier can repeat.
  constexpr void add_fixed(part kind, int a, int b) {
    add(kind, a, b);
    settle();
  }

  /// Adds a character. It goes to the text at the end, if there is one.
  constexpr void add_text(char32_t c) {
    const int unit = add_unit(c);
    if (ends_with_text) {
      ++nodes[count.nodes - 1].b;
      return;
    }
    add(part::text, unit, 1);
    ends_with_text = true;
  }

  /// Adds more characters to the text at the end.
  constexpr void add_more(const char32_t *text, int size) {
    for (int i = 0; i < size; ++i) {
      units[count.units + i] = text[i];
    }
    count.units += size;
    nodes[count.nodes - 1].b += size;
  }

  /// Adds a set of one item, which had no brackets.
  constexpr void add_bare_set(set_item item) {
    const bool negative = item.negative;
    item.negative = false;
    add_item(item);
    add(part::one_of, add_set(count.items - 1, negative, true));
  }

  /// Switches an option on or off for what comes next. The options of mode_bit
  /// have a bit for being off, too, and the next parts have to know about them.
  constexpr void switch_mode(const mode_word &one, bool on) {
    const unsigned for_parts = 0xFF;
    const unsigned both = one.on | one.off;
    const unsigned chosen = on ? one.on : one.off & for_parts;
    mode = static_cast<unsigned short>((mode & ~both) | chosen);
    if ((both & for_parts) != 0) {
      add_fixed(part::mode, on ? one.word[0] : -one.word[0], none);
    }
  }

  /// The same for the option that has only this letter.
  constexpr void switch_mode(char letter, bool on) {
    for (const mode_word &one : mode_words) {
      if (one.word[0] == letter && one.word[1] == '\0') {
        switch_mode(one, on);
      }
    }
  }

  /// Adds a part that names a group by its number, or by a name.
  constexpr void refer(part kind, int number, int name, int at) {
    add(kind, number, name);
    references[reference_count++] = {top().last.first, at};
  }

  /// Whether the last part only asks something about its place. In a group, it
  /// can still be repeated.
  constexpr bool ends_with_place() const {
    const int last = top().last.first;
    return !ends_with_group && last != none && is_about_place(nodes[last].kind);
  }

  /// Repeats the last part, or the last character of a text. Gives false when
  /// there is none.
  constexpr bool repeat(int low, int high, int traits) {
    split_text();
    const row what = top().last;
    if (what.first == none) {
      return false;
    }
    const bool is_simple =
        what.first == what.last && is_character(nodes[what.first]);
    traits |= (is_simple ? simple : 0) | (fills ? filled : 0);
    int loop = enclose(what, part::loop, low, high, traits);
    if ((traits & (possessive | simple)) == possessive) {
      loop = enclose({loop, loop}, part::atomic, none, none, possessive);
    }
    top().last = {loop, loop};
    settle();
    return true;
  }

  constexpr void begin(part kind, int a = none, int b = none, int traits = 0) {
    if (depth > 0) {
      settle();
    }
    open[depth++] = {
        kind,      static_cast<unsigned char>(traits),
        mode,      a,
        b,         0,
        0,         empty_row,
        empty_row, empty_row,
    };
    looks += kind == part::look ? 1 : 0;
    if (kind == part::group) {
      newest = a;
      count.groups = a > count.groups ? a : count.groups;
    }
    if (kind == part::group && b != none && find_name(b).number == 0) {
      find_name(b) = {b, a};
    }
    begin_branch();
  }

  /// Goes on with the next branch of the group.
  constexpr void next_branch() {
    end_branch();
    reuse_numbers();
    ++top().bars;
    begin_branch();
  }

  /// Ends the group, adds it to the one around it, and gives its number.
  constexpr int end() {
    if (top().bars > 0 || top().kind == part::test) {
      end_branch();
    }
    settle();
    reuse_numbers();
    const open_group &group = open[--depth];
    mode = group.mode;
    looks -= group.kind == part::look ? 1 : 0;
    row inside = get_inside(group);
    if (group.kind == part::branch) {
      if (inside.first == none) {
        const int empty = make(part::text, count.units, 0);
        inside = {empty, empty};
      }
      add(inside);
      newest = group.a != none ? group.b : newest;
      return none;
    }
    const int me = enclose(inside, group.kind, group.a, group.b, group.traits);
    if (group.kind == part::group) {
      add_group(me);
    } else if (group.kind == part::test) {
      add_test(group, me);
    }
    if (depth == 0) {
      return me;
    }
    if (group.kind == part::look && top().waits_for_look()) {
      top().branches = {me, me};
    } else {
      add(me);
    }
    return me;
  }

  /// Looks for the groups that parts have named. Gives the first reference
  /// whose group isn't there, or none.
  constexpr int resolve() {
    for (int i = 0; i < reference_count; ++i) {
      node &who = nodes[references[i].node];
      if (who.b != none) {
        resolve_name(who);
      }
      const bool may_be_all =
          who.kind == part::call || (who.traits & in_call) != 0;
      if (!has_group(who.a) && (!may_be_all || who.a != 0)) {
        return i;
      }
      who.b = groups[who.a];
    }
    return none;
  }

  /// The name of the group that has a number already, or none.
  constexpr int name_of(int number) const {
    return has_group(number) ? nodes[groups[number]].b : none;
  }

  /// The last part is complete, because no quantifier has come.
  constexpr void settle() {
    open_group &here = top();
    if (here.last.first == none) {
      return;
    }
    if (!merge(here.done.last, here.last.first)) {
      append(here.done, here.last);
    }
    here.last = empty_row;
    ends_with_text = false;
  }

  /// The entry of a name, which is empty when no group has it yet. Its place
  /// comes from the letters, so that not all names have to be compared.
  constexpr known_name &find_name(int name) {
    unsigned place = 0;
    for (const char32_t *at = units + name; *at != U'\0'; ++at) {
      place = (place * 31) + *at;
    }
    const auto size = static_cast<unsigned>(most_names);
    for (place %= size; names[place].number != 0; place = (place + 1) % size) {
      if (is_same_name(units + names[place].text, units + name)) {
        break;
      }
    }
    return names[place];
  }

private:
  /// What a group has inside: a row, or a choice between branches.
  constexpr row get_inside(const open_group &group) {
    row inside = group.branches;
    append(inside, group.done);
    if (group.bars == 0 || group.kind == part::test) {
      return inside;
    }
    const int either = enclose(inside, part::either);
    set_around(either);
    return {either, either};
  }

  /// Keeps in mind that a test may ask for a group, which can come later.
  constexpr void add_test(const open_group &group, int me) {
    set_around(me);
    if (group.a != none || group.b != none) {
      references[reference_count++] = {me, group.at};
    }
  }

  static constexpr bool is_character(const node &one) {
    return one.kind == part::dot || one.kind == part::one_of ||
           (one.kind == part::text && one.b == 1);
  }

  /// Finds the number of the group that a part names. (?(R1)...) asks for a
  /// group with the name R1 first, and only then for a call of group 1.
  constexpr void resolve_name(node &who) {
    const int number = find_name(who.b).number;
    const bool may_be_call = who.traits == in_call;
    if (!may_be_call || number != 0) {
      who.a = number != 0 ? number : no_group;
      who.traits = may_be_call ? by_name : who.traits | by_name;
    }
  }

  /// Tells the branches of a part, and a look that decides, where they are.
  constexpr void set_around(int me) {
    for (int i = nodes[me].first; i >= 0; i = nodes[i].next) {
      nodes[i].a = me;
    }
  }

  constexpr bool has_group(int number) const {
    return number > 0 && number <= count.groups &&
           nodes[groups[number]].kind == part::group &&
           nodes[groups[number]].a == number;
  }

  /// Notes which part a group is. Of several groups with one number, that is
  /// the first one, and it has the name of all.
  constexpr void add_group(int me) {
    const int number = nodes[me].a;
    if (!has_group(number)) {
      groups[number] = me;
    } else if (nodes[me].b != none) {
      nodes[groups[number]].b = nodes[me].b;
    }
  }

  /// In (?|...), the groups of each branch have the same numbers again.
  constexpr void reuse_numbers() {
    open_group &here = top();
    if (here.kind == part::branch && here.a != none) {
      here.b = newest > here.b ? newest : here.b;
      newest = here.a;
    }
  }

  /// Makes a part of its own of the last character of a text.
  constexpr void split_text() {
    if (!ends_with_text) {
      return;
    }
    node &text = nodes[count.nodes - 1];
    if (text.b > 1) {
      --text.b;
      add(part::text, text.a + text.b, 1);
    }
  }

  /// Makes one text of two, if the second one is the newest part.
  constexpr bool merge(int left, int right) {
    if (left == none || right != count.nodes - 1) {
      return false;
    }
    node &before = nodes[left];
    const node &behind = nodes[right];
    if (before.kind != part::text || behind.kind != part::text ||
        before.mode != behind.mode || before.a + before.b != behind.a) {
      return false;
    }
    before.b += behind.b;
    --count.nodes;
    return true;
  }

  /// A branch of a look at what comes before begins with the way back.
  constexpr void begin_branch() {
    if (top().kind == part::look && (top().traits & behind) != 0) {
      add_fixed(part::back, 0, 0);
      goes_back = true;
    }
  }

  constexpr void end_branch() {
    settle();
    open_group &here = top();
    const int branch = enclose(here.done, part::branch);
    append(here.branches, {branch, branch});
    here.done = empty_row;
  }
};

} // namespace notre::detail

#endif
