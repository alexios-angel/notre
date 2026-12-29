#ifndef NOTRE__NEEDLES__HPP
#define NOTRE__NEEDLES__HPP

#include "byte_test.hpp"
#include "plan.hpp"

// Chooses what a search looks for before it tries the pattern. Nearly every
// match has a few characters at known places that are rare in texts, so for
// [a-z]shing a search can look for a g four places behind an s. These are the
// needles, and there is one for each way through the pattern.
//
// Something of any length may come before them, as in [a-z]+ing. Then the
// search goes back from the needle to the first place where a match can begin.

namespace notre::detail {

// How often texts have a character

/// How many of 1,000 characters of an English text are the one. This only has
/// to be good enough to choose between them.
constexpr int frequency_of(char32_t c) {
  constexpr unsigned char letters[]{65, 12, 22, 35, 100, 18, 17, 50, 55,
                                    1,  6,  32, 20, 56,  60, 14, 1,  48,
                                    50, 73, 23, 8,  19,  1,  16, 1};
  if (c >= U'a' && c <= U'z') {
    return letters[c - U'a'];
  }
  return c == U' ' ? 170 : c == U'\n' ? 20 : c > U' ' && c < 127 ? 4 : 1;
}

struct frequencies {
  int below[257]; ///< of all characters below one, together

  constexpr frequencies() : below{} {
    for (char32_t c = 0; c < 256; ++c) {
      below[c + 1] = below[c] + frequency_of(c);
    }
  }

  constexpr int of(const byte_range &range) const {
    const int other_case = range.bits == 0 ? 0
                                           : below[range.high + 1 - case_bit] -
                                                 below[range.low - case_bit];
    return below[range.high + 1] - below[range.low] + other_case;
  }

  /// How many of a million places have it.
  constexpr int chance_of(const byte_range &range) const {
    return of(range) * 1000 / below[256] * 1000;
  }
};

inline constexpr frequencies frequency_table;

// Ranges around sets

/// The range from the first to the last byte of a set that isn't empty.
constexpr byte_range range_around(const byte_set &set, unsigned char bits) {
  const byte_set others = all_others(set);
  const char32_t low = find_byte(set, 0);
  char32_t high = low;
  for (char32_t next = low; next < 256; next = find_byte(set, high + 1)) {
    high = find_byte(others, next) - 1;
  }
  return {bits, static_cast<unsigned char>(low),
          static_cast<unsigned char>(high)};
}

/// The best range that has all of a set. It may have other bytes, too. For no
/// bytes at all it is a range of one.
constexpr byte_range cover(const byte_set &set) {
  const byte_range plain = range_around(set, 0);
  byte_set folded = set;
  for (std::uint64_t &word : folded.words) {
    word = (word | word << case_bit) & ~std::uint64_t{0} << case_bit;
  }
  const byte_range any_case = range_around(folded, case_bit);
  return any_case.low >= case_bit &&
                 frequency_table.of(any_case) < frequency_table.of(plain)
             ? any_case
             : plain;
}

// Needles

/// One character of a needle: a byte that is in a range.
struct needle_test {
  byte_range range;
  unsigned char offset; ///< from where the needle begins
};

inline constexpr int most_needles = 8;
inline constexpr int most_tests = 3;

/// The needles of a pattern, or none when it is as good to try all places.
struct needle_plan {
  needle_test tests[most_needles][most_tests];
  int count;     ///< how many needles there are
  int size;      ///< how many tests each of them has
  length before; ///< how much of a match comes before them
  byte_set head; ///< the characters that can be there
  int cost;      ///< for 16 places, in thousandths of a step
};

/// Follows one way through a pattern, as long as each character has its place.
struct tracer {
  const program &code;
  const part_plan *plans;
  unsigned char mode;
  int choice;      ///< says which way it takes at each turn
  int choices = 1; ///< how many ways there are up to here
  int length = 0;
  bool is_open = true;
  byte_range at[16]{};
  int chances[16]{}; ///< that a place has them, in a million

  constexpr void follow_row(int i) {
    for (; i >= 0 && is_open; i = code.nodes[i].next) {
      follow(i);
    }
  }

private:
  constexpr void follow(int i) {
    const node &me = code.nodes[i];
    if (plans[i].is_single) {
      add(cover(plans[i].begins.bytes));
    } else if (me.kind == part::text) {
      follow_text(me);
    } else if (me.kind == part::group || me.kind == part::atomic) {
      follow_row(me.first);
    } else if (me.kind == part::either) {
      follow_branch(i);
    } else if (me.kind == part::loop) {
      for (int round = 0; round < me.a && round < 16; ++round) {
        follow_row(me.first);
      }
      is_open = is_open && me.a == me.b;
    } else if (plans[i].size.most != 0) {
      end_with(i);
    }
  }

  /// Follows a text. One with a character that isn't a byte matches nowhere in
  /// bytes, so it doesn't matter what is looked for.
  constexpr void follow_text(const node &me) {
    const bool any_case = has_mode(me, mode, folds, keeps_case);
    for (int i = me.a; i < me.a + me.b; ++i) {
      const char32_t c = code.units[i];
      const unsigned char bits = any_case && other_case(c) != c ? case_bit : 0;
      const auto byte = static_cast<unsigned char>(c | bits);
      add({bits, byte, byte});
    }
  }

  constexpr void follow_branch(int either) {
    int count = 0;
    for (int i = code.nodes[either].first; i >= 0; i = code.nodes[i].next) {
      ++count;
    }
    if (choices * count > most_needles) {
      end_with(either);
      return;
    }
    int branch = code.nodes[either].first;
    for (int i = choice / choices % count; i > 0; --i) {
      branch = code.nodes[branch].next;
    }
    choices *= count;
    follow_row(code.nodes[branch].first);
  }

  /// Ends with a part of which only the first character has its place.
  constexpr void end_with(int i) {
    if (!plans[i].can_be_empty()) {
      add(cover(plans[i].begins.bytes));
    }
    is_open = false;
  }

  constexpr void add(const byte_range &range) {
    if (is_open) {
      at[length] = range;
      chances[length] = frequency_table.chance_of(range);
      ++length;
      is_open = length < 16;
    }
  }
};

/// Chooses the needles.
struct needle_chooser {
  const program &code;
  const part_plan *plans;
  unsigned char mode;

  /// Tries the begin of the pattern, and then what comes behind the parts that
  /// have no fixed length.
  constexpr needle_plan choose() const {
    needle_plan best{};
    best.cost = 40000; // of trying all places
    length before = no_length;
    byte_set head{};
    int tries = 0;
    bool is_fixed = false;
    for (int i = code.nodes[code.count.nodes - 1].first; i >= 0 && tries < 4;
         i = code.nodes[i].next) {
      if (!is_fixed) {
        needle_plan one = begin_at(i);
        one.before = before;
        one.head = head;
        best = one.count > 0 && one.cost < best.cost ? one : best;
        ++tries;
      }
      before = before + plans[i].size;
      is_fixed = plans[i].size.least == plans[i].size.most;
      for (int word = 0; word < 4; ++word) {
        head.words[word] |= plans[i].inside.bytes.words[word];
      }
    }
    return best;
  }

private:
  /// The needles for all ways from part i on.
  constexpr needle_plan begin_at(int i) const {
    needle_plan all{};
    int ways = 1;
    for (all.count = 0; all.count < ways; ++all.count) {
      tracer one{code, plans, mode, all.count};
      one.follow_row(i);
      if (one.length == 0) {
        return {};
      }
      take_best(one, all.tests[all.count]);
      ways = ways > one.choices ? ways : one.choices;
    }
    for (int size = 1; size <= most_tests; ++size) {
      const int cost = cost_of(all, size);
      if (size == 1 || cost < all.cost) {
        all.cost = cost;
        all.size = size;
      }
    }
    return all;
  }

  /// Takes the rarest characters. When there are too few, one is there twice.
  static constexpr void take_best(tracer &from, needle_test *tests) {
    int best = 0;
    for (int i = 0; i < most_tests; ++i) {
      for (int k = 0; k < from.length; ++k) {
        best = from.chances[k] < from.chances[best] ? k : best;
      }
      tests[i] = {from.at[best], static_cast<unsigned char>(best)};
      if (i + 1 < from.length) {
        from.chances[best] = 1000000;
      }
    }
  }

  /// A test takes about one step for 16 places. A place where all tests of a
  /// needle are right, but no match begins, takes about 30, and texts may have
  /// more of them than English ones.
  static constexpr int cost_of(const needle_plan &all, int size) {
    int cost = 0;
    for (int i = 0; i < all.count; ++i) {
      int chance = 1000000;
      for (int k = 0; k < size; ++k) {
        const needle_test &one = all.tests[i][k];
        const bool is_new = k == 0 || one.offset != all.tests[i][k - 1].offset;
        const int same =
            is_new ? frequency_table.chance_of(one.range) : 1000000;
        chance = chance / 1000 * (same / 1000);
      }
      cost += 1000 * size + chance * 16 / 1000 * 60;
    }
    return cost;
  }
};

} // namespace notre::detail

#endif
