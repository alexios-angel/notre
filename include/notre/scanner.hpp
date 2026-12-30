#ifndef NOTRE_SCANNER_HPP
#define NOTRE_SCANNER_HPP

#include "byte_test.hpp"
#include "next_set.hpp"
#include "sets.hpp"
#include "state.hpp"
#include "subject.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <utility>
#endif

// Reads the characters of a subject at run time. Nothing here knows the
// pattern: a test is a type that says which characters are right, and patterns
// share the code for the tests that they have in common.

namespace notre::detail {

// Tests

/// Finds every character right.
struct any_test {
  static constexpr bool has(char32_t) { return true; }
};

/// Tests for characters that can be larger than a byte. Some of the large ones
/// are only right if that says so.
template <typename Bytes, share Others, typename Some> struct wide_test {
  NOTRE_PART static constexpr bool has(char32_t c) {
    if constexpr (Others == share::some) {
      return c < 256 ? Bytes::has(c) : Some::has(c);
    } else {
      return c < 256 ? Bytes::has(c) : Others == share::all;
    }
  }
};

/// Tests for a character of a word, which is what \w has.
struct word_test {
  static constexpr bool has(char32_t c) {
    constexpr unsigned kinds = 0x3F; // digits, letters and _
    return c < 128 && (kinds_table.of[c] & kinds) != 0;
  }
};

// Texts

/// Bytes that are compared at once.
struct letter_pack {
  int offset;         ///< where they are in the text
  std::uint64_t bits; ///< that are set in the subject first, to ignore case
  std::uint64_t value;
};

/// A text of a pattern as packs that are as large as possible. The last one
/// may have letters that the one before has, too.
struct packed_text {
  const char32_t *letters;
  int count;
  bool folds;

  constexpr int pack_size() const {
    int size = 1;
    while (size < 8 && 2 * size <= count) {
      size *= 2;
    }
    return size;
  }

  constexpr int pack_count() const {
    return (count + pack_size() - 1) / pack_size();
  }

  constexpr letter_pack get(int pack) const {
    const int last = count - pack_size();
    letter_pack all{
        pack * pack_size() < last ? pack * pack_size() : last,
        0,
        0,
    };
    for (int i = pack_size() - 1; i >= 0; --i) {
      const char32_t c = letters[all.offset + i];
      const char32_t bit = folds && other_case(c) != c ? case_bit : 0;
      all.bits = all.bits << 8 | bit;
      all.value = all.value << 8 | c | bit;
    }
    return all;
  }

  /// Whether the letters are bytes.
  constexpr bool is_bytes() const {
    bool all = true;
    for (int i = 0; i < count; ++i) {
      all = all && letters[i] < 256;
    }
    return all;
  }
};

template <int Size>
using word_of_size = std::conditional_t<
    Size == 8, std::uint64_t,
    std::conditional_t<
        Size == 4, std::uint32_t,
        std::conditional_t<Size == 2, std::uint16_t, std::uint8_t>>>;

// The scanner

template <typename Text> struct scanner {
  using iterator = typename Text::iterator;

  static constexpr bool is_bytes = sizeof(*std::declval<iterator>()) == 1;

  /// Whether the length of the rest of the subject is known.
  static constexpr bool knows_length =
      std::is_same_v<iterator, decltype(Text::end)> &&
      is_random_access<iterator>;

  const Text &text;

  /// Whether there are so many characters more. Where that takes long to find
  /// out, each character is looked for when it is its turn.
  template <int Count>
  NOTRE_PART bool has_room([[maybe_unused]] iterator here) const {
    if constexpr (!knows_length || Count == 0) {
      return true;
    } else if constexpr (Count == 1) {
      return here != text.end;
    } else {
      return text.end - here >= Count;
    }
  }

  /// Whether the next character is right.
  template <typename Test> NOTRE_PART bool is_next(iterator here) const {
    return here != text.end && Test::has(code_of(*here));
  }

  /// Takes right characters, at least Least and at most Most. For the least
  /// ones, has_room() has to come first.
  template <typename Test, int Least, int Most>
  NOTRE_PART bool take(iterator &here) const {
    for (int i = 0; i < Least; ++i) {
      if ((!knows_length && here == text.end) || !Test::has(code_of(*here))) {
        return false;
      }
      ++here;
    }
    if constexpr (Most == none) {
      take_all<Test>(here);
    } else if constexpr (Most > Least) {
      for (int i = Least; i < Most && is_next<Test>(here); ++i) {
        ++here;
      }
    }
    return true;
  }

  /// Whether the letters of a pack are in the text that begins here.
  template <typename Word>
  NOTRE_PART static bool has_pack(iterator here, letter_pack pack) {
    Word next{};
    std::memcpy(&next, &here[pack.offset], sizeof(next));
    return (next | static_cast<Word>(pack.bits)) ==
           static_cast<Word>(pack.value);
  }

  /// Takes one letter. For it, too, has_room() has to come first.
  NOTRE_PART bool take_letter(iterator &here, char32_t letter,
                              unsigned char cases) const {
    if ((!knows_length && here == text.end) ||
        !is_same(code_of(*here), letter, cases)) {
      return false;
    }
    ++here;
    return true;
  }

  /// Takes the same text again that a group has matched.
  bool take_again(iterator &here, const group_state<iterator> &group,
                  unsigned char cases) const {
    for (iterator i = group.begin; group.is_set != 0 && i != group.end; ++i) {
      if (here == text.end || !is_same(code_of(*here), code_of(*i), cases)) {
        return false;
      }
      ++here;
    }
    return group.is_set != 0;
  }

  /// Goes back by some characters, if there are so many.
  NOTRE_PART bool go_back(iterator &here, int count) const {
    while (count > 0 && here != text.begin) {
      text.step_back(here);
      --count;
    }
    return count == 0;
  }

  /// Whether a word begins or ends here.
  template <typename Test> NOTRE_PART bool is_word_edge(iterator here) const {
    const bool goes_on = is_next<Test>(here);
    bool was_there = here != text.begin;
    if (was_there) {
      text.step_back(here);
      was_there = Test::has(code_of(*here));
    }
    return was_there != goes_on;
  }

  /// Whether the character before this place ends a line.
  bool is_behind_line_end(iterator here) const {
    text.step_back(here);
    return code_of(*here) == U'\n';
  }

  /// Whether this is the end, or a last line ends here.
  bool is_at_last_line_end(iterator here) const {
    if (here != text.end && code_of(*here) == U'\n') {
      ++here;
    }
    return here == text.end;
  }

private:
  /// Takes right characters as long as there are some. Those of a set with
  /// letters often come in long rows.
  template <typename Test> NOTRE_PART void take_all(iterator &here) const {
    if constexpr (knows_length && Test::has(U'e')) {
      if (take_fours<Test>(here)) {
        return;
      }
    }
    while (is_next<Test>(here)) {
      ++here;
    }
  }

  /// Looks at four characters in each round. Says whether it has come to a
  /// wrong one.
  template <typename Test> NOTRE_PART bool take_fours(iterator &here) const {
    for (; text.end - here >= 4; here += 4) {
      const int count = count_right<Test>(here);
      if (count < 4) {
        here += count;
        return true;
      }
    }
    return false;
  }

  /// How many of the next four characters are right, up to the first wrong one.
  template <typename Test> NOTRE_PART static int count_right(iterator here) {
    int count = 0;
    while (count < 4 && Test::has(code_of(here[count]))) {
      ++count;
    }
    return count;
  }
};

} // namespace notre::detail

#endif
