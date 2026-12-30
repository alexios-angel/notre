#ifndef NOTRE_NEEDLES_HPP
#define NOTRE_NEEDLES_HPP

#include "../ctll/fixed_string.hpp"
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
  constexpr unsigned char letters[]{
      65, 12, 22, 35, 100, 18, 17, 50, 55, 1,  6, 32, 20,
      56, 60, 14, 1,  48,  50, 73, 23, 8,  19, 1, 16, 1,
  };
  if (c >= U'a' && c <= U'z') {
    return letters[c - U'a'];
  }
  if (c == U' ') {
    return 170;
  }
  if (c == U'\n') {
    return 20;
  }
  return c > U' ' && c < 127 ? 4 : 1;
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
  return {
      bits,
      static_cast<unsigned char>(low),
      static_cast<unsigned char>(high),
  };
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

inline constexpr int most_needles = 8;
inline constexpr int most_tests = 4;

/// What a match can have before a needle.
struct needle_front {
  length size;   ///< of all but the loop
  byte_set head; ///< the characters that can be in that
  int loop; ///< the part right before the needle, if that repeats a character
};

/// The needles of a pattern, or none when it is as good to try all places.
/// Each one has a few characters, and all have them at the same places.
struct needle_plan {
  byte_range tests[most_needles][most_tests];
  unsigned char offsets[most_tests]; ///< from where a needle begins
  int count;                         ///< how many needles there are
  int size;                          ///< how many tests each of them has
  needle_front front;
  int cost; ///< for 16 places, in thousandths of a step
};

inline constexpr needle_plan no_needles{{}, {}, 0, 0, {no_length, {}, none}, 0};

/// Whether each character of a set is a byte, and the same one in UTF-8.
constexpr bool is_ascii(const next_set &set) {
  return set.others == share::nothing &&
         (set.bytes.words[2] | set.bytes.words[3]) == 0;
}

/// Whether a set has any character of ASCII.
constexpr bool has_ascii(const next_set &set) {
  return (set.bytes.words[0] | set.bytes.words[1]) != 0;
}

/// Follows one way through a pattern, as long as each character has its place.
struct tracer {
  const program &code;
  const part_plan *plans;
  unsigned char mode;
  bool in_utf8;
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
    if (me.kind == part::text) {
      follow_text(me);
    } else if (plans[i].is_single) {
      add_set(i);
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
    const unsigned char cases = cases_of(me, mode);
    for (int i = me.a; i < me.a + me.b; ++i) {
      const char32_t c = code.units[i];
      if (in_utf8 && c > 127) {
        add_encoded(c, cases);
      } else {
        const bool has_two = cases != 0 && other_case(c) != c;
        const unsigned char bits = has_two ? case_bit : 0;
        const auto byte = static_cast<unsigned char>(c | bits);
        add(byte_range{bits, byte, byte});
      }
    }
  }

  /// Adds the units that a character beyond ASCII has in UTF-8. What comes
  /// behind it has its place only if its other cases have as many. And U+FFFD
  /// is also what broken units are read as.
  constexpr void add_encoded(char32_t c, unsigned char cases) {
    byte_set all[4]{};
    char units[4]{};
    const auto size = ctll::detail::encode_utf8(c, units) - units;
    is_open = is_open && c != 0xFFFD;
    char32_t same = c;
    do {
      is_open =
          is_open && ctll::detail::encode_utf8(same, units) - units == size;
      for (int i = 0; i < size; ++i) {
        const auto unit = static_cast<unsigned char>(units[i]);
        all[i].add(code_range{unit, unit});
      }
      same = (cases & all_cases) != 0 ? next_case(same) : c;
    } while (same != c);
    for (int i = 0; i < size; ++i) {
      add(cover(all[i]), i == 0 ? 400000 : 30000);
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
      add_set(i);
    }
    is_open = false;
  }

  /// Adds the first character of a part. In UTF-8, others than those of ASCII
  /// take more than one byte, so nothing behind them has its place. But they
  /// begin with a byte that isn't in ASCII.
  constexpr void add_set(int i) {
    const next_set &begins = plans[i].begins;
    if (!in_utf8 || is_ascii(begins)) {
      add(cover(begins.bytes));
      return;
    }
    if (!has_ascii(begins)) {
      add(first_units(code.nodes[i]), 35000);
    }
    is_open = false;
  }

  /// With which units characters beyond ASCII begin. That is known exactly when
  /// a set has nothing but ranges. Broken units read as U+FFFD, and they can
  /// begin with any.
  constexpr byte_range first_units(const node &me) const {
    byte_set first{};
    bool is_exact = me.kind == part::one_of && !code.sets[me.a].negative &&
                    cases_of(me, mode) == 0;
    const int begin = is_exact ? code.sets[me.a].first : 0;
    const int end = is_exact ? begin + code.sets[me.a].count : 0;
    for (int i = begin; i < end; ++i) {
      const set_item &item = code.items[i];
      is_exact = is_exact && item.kind == item_kind::range && !item.negative &&
                 (item.high < 0xFFFD || item.low > 0xFFFD);
      first.add(code_range{first_unit(item.low), first_unit(item.high)});
    }
    return is_exact ? cover(first) : byte_range{0, 0x80, 0xFF};
  }

  static constexpr unsigned char first_unit(char32_t c) {
    char units[4]{};
    ctll::detail::encode_utf8(c, units);
    return c > 0x10FFFF ? 0xFF : static_cast<unsigned char>(units[0]);
  }

  constexpr void add(const byte_range &range) {
    add(range, frequency_table.chance_of(range));
  }

  constexpr void add(const byte_range &range, int chance) {
    if (is_open) {
      at[length] = range;
      chances[length] = chance;
      ++length;
      is_open = length < 16;
    }
  }
};

/// The characters that come next for each way through a pattern.
struct all_ways {
  byte_range at[most_needles][16]{};
  int chances[most_needles][16]{}; ///< that a place has them, in a million
  int count = 1;
  int length = 16; ///< as far as all ways have some

  constexpr void add(int way, const tracer &one) {
    for (int i = 0; i < one.length; ++i) {
      at[way][i] = one.at[i];
      chances[way][i] = one.chances[i];
    }
    count = one.choices > count ? one.choices : count;
    length = one.length < length ? one.length : length;
  }
};

/// Chooses at which places the needles have their tests.
struct test_chooser {
  const all_ways &all;
  needle_plan plan = no_needles;
  int hits[most_needles]{}; ///< of each needle so far, in a million places

  /// Takes the places where the characters are the rarest, as long as one more
  /// is worth its time. A test takes about one step for 16 places. A place
  /// where all tests of a needle are right, but no match begins, takes about
  /// 30, and texts may have more of them than English ones.
  constexpr needle_plan choose() {
    plan.cost = 1000000000;
    while (plan.size < most_tests && plan.size < all.length) {
      const int place = find_rarest();
      const int cost = (1000 * (plan.size + 1) * all.count) +
                       (count_hits(place) / 1000 * 16 * 60);
      if (cost >= plan.cost) {
        break;
      }
      plan.cost = cost;
      add(place);
    }
    return plan;
  }

private:
  constexpr void add(int place) {
    for (int way = 0; way < all.count; ++way) {
      hits[way] = count_hits(way, place);
      plan.tests[way][plan.size] = all.at[way][place];
    }
    plan.offsets[plan.size++] = static_cast<unsigned char>(place);
    plan.count = all.count;
  }

  constexpr int find_rarest() const {
    int best = 0;
    int least = 1000000000;
    for (int place = 0; place < all.length; ++place) {
      bool is_new = true;
      for (int i = 0; i < plan.size; ++i) {
        is_new = is_new && plan.offsets[i] != place;
      }
      const int sum = is_new ? count_hits(place) : least;
      best = sum < least ? place : best;
      least = sum < least ? sum : least;
    }
    return best;
  }

  /// How many hits all needles have with one more test at a place.
  constexpr int count_hits(int place) const {
    int sum = 0;
    for (int way = 0; way < all.count; ++way) {
      sum += count_hits(way, place);
    }
    return sum;
  }

  /// The same for one needle. The letters of a word don't come together by
  /// chance: where one test is right, the odds of the others are about four
  /// times as high.
  constexpr int count_hits(int way, int place) const {
    const int chance = all.chances[way][place];
    const int share = chance / 1000;
    return plan.size == 0
               ? chance
               : hits[way] / 1000 * (4000 * share / (1000 + (3 * share)));
  }
};

/// Chooses the needles.
struct needle_chooser {
  const program &code;
  const part_plan *plans;
  unsigned char mode;
  bool in_utf8;

  /// Tries the begin of the pattern, and then what comes behind the parts that
  /// have no fixed length.
  constexpr needle_plan choose() const {
    needle_plan best = no_needles;
    best.cost = 40000; // of trying all places
    needle_front front = no_needles.front;
    int tries = 0;
    bool is_fixed = false;
    for (int i = code.nodes[code.count.nodes - 1].first; i >= 0 && tries < 4;
         i = in_utf8 && !is_ascii(plans[i].inside) ? none
                                                   : code.nodes[i].next) {
      if (!is_fixed) {
        needle_plan one = begin_at(i);
        one.front = front;
        best = one.count > 0 && one.cost < best.cost ? one : best;
        ++tries;
      }
      add(front, i);
      is_fixed = plans[i].size.least == plans[i].size.most;
    }
    return best;
  }

private:
  /// Adds a part to what comes before a needle.
  constexpr void add(needle_front &front, int i) const {
    const length &size = plans[i].size;
    // Only a loop that can be long is worth the time that it takes to go back
    // over it.
    const bool is_loop = is_over_single(code.nodes[i], code.nodes, plans) &&
                         (size.most == none || size.most - size.least > 8);
    if (front.loop != none) {
      put(front, plans[front.loop]);
    }
    if (!is_loop) {
      put(front, plans[i]);
    }
    front.loop = is_loop ? i : none;
  }

  static constexpr void put(needle_front &front, const part_plan &one) {
    front.size = front.size + one.size;
    for (int word = 0; word < 4; ++word) {
      front.head.words[word] |= one.inside.bytes.words[word];
    }
  }

  /// The needles for all ways from part i on.
  constexpr needle_plan begin_at(int i) const {
    all_ways all;
    for (int way = 0; way < all.count; ++way) {
      tracer one{code, plans, mode, in_utf8, way};
      one.follow_row(i);
      all.add(way, one);
    }
    return test_chooser{all}.choose();
  }
};

} // namespace notre::detail

#endif
