#ifndef NOTRE_NEXT_SET_HPP
#define NOTRE_NEXT_SET_HPP

#include "sets.hpp"

// Sets of what can come next in a subject. The plan of a pattern compares
// them, to find out where the next character decides how to go on.

namespace notre::detail {

/// How many of the characters from 256 on are in a set.
enum class share : unsigned char { nothing, some, all };

/// What can come next in a subject.
struct next_set {
  byte_set bytes; ///< the characters below 256
  share others;   ///< the characters from 256 on
  bool end;       ///< the end of the subject

  constexpr void add(code_range more) {
    bytes.add(more);
    if (more.high > 255 && others == share::nothing) {
      others = share::some;
    }
  }

  // These two run for every part of a pattern while compiling, and there every
  // turn of a loop costs.

  constexpr void add(const next_set &more) {
    bytes.words[0] |= more.bytes.words[0];
    bytes.words[1] |= more.bytes.words[1];
    bytes.words[2] |= more.bytes.words[2];
    bytes.words[3] |= more.bytes.words[3];
    others = others > more.others ? others : more.others;
    end = end || more.end;
  }

  /// Whether both can have the same thing.
  constexpr bool meets(const next_set &other) const {
    return (end && other.end) ||
           (others != share::nothing && other.others != share::nothing) ||
           ((bytes.words[0] & other.bytes.words[0]) |
            (bytes.words[1] & other.bytes.words[1]) |
            (bytes.words[2] & other.bytes.words[2]) |
            (bytes.words[3] & other.bytes.words[3])) != 0;
  }

  /// Whether both surely have the same characters.
  constexpr bool equals(const next_set &other) const {
    bool same = others == other.others && others != share::some;
    for (int i = 0; i < 4; ++i) {
      same = same && bytes.words[i] == other.bytes.words[i];
    }
    return same;
  }

  /// Adds the other case of every letter.
  constexpr void fold() {
    constexpr std::uint64_t upper = 0x07FFFFFE;
    const std::uint64_t letters = bytes.words[1];
    bytes.words[1] |= (letters & upper) << 32 | ((letters >> 32) & upper);
  }

  /// Takes all characters that aren't in the set.
  constexpr void invert() {
    for (std::uint64_t &word : bytes.words) {
      word = ~word;
    }
    if (others != share::some) {
      others = others == share::nothing ? share::all : share::nothing;
    }
  }
};

/// Every character, and the end of the subject.
inline constexpr next_set anything{
    {
        {
            ~std::uint64_t{0},
            ~std::uint64_t{0},
            ~std::uint64_t{0},
            ~std::uint64_t{0},
        },
    },
    share::all,
    true,
};

inline constexpr next_set only_the_end{{}, share::nothing, true};

constexpr bool is_anything(const next_set &set) {
  std::uint64_t all = ~std::uint64_t{0};
  for (const std::uint64_t word : set.bytes.words) {
    all &= word;
  }
  return all == ~std::uint64_t{0} && set.others == share::all && set.end;
}

/// The characters of a class that has a name.
constexpr next_set characters_of(char_class which) {
  const class_ranges known = ranges_of(which);
  next_set all{};
  for (int i = 0; i < known.count; ++i) {
    all.add(known.ranges[i]);
  }
  return all;
}

/// The characters of an item that only its function knows.
constexpr next_set ask_for_characters(const set_item &item, bool folds) {
  next_set all{};
  for (char32_t c = 0; c < 256; ++c) {
    if (item.has(c, folds)) {
      all.add(code_range{c, c});
    }
  }
  all.others = share::some;
  return all;
}

/// The characters of an item of a set.
constexpr next_set characters_of(const set_item &item, bool folds) {
  next_set all{};
  if (item.kind >= item_kind::property) {
    all = ask_for_characters(item, folds);
  } else {
    if (item.kind == item_kind::range) {
      all.add(code_range{item.low, item.high});
    } else {
      all = characters_of(static_cast<char_class>(item.low));
    }
    if (folds) {
      all.fold();
    }
  }
  if (item.negative) {
    all.invert();
  }
  return all;
}

/// The characters of set number me.
constexpr next_set characters_of(const program &code, int me, bool folds) {
  const char_set &set = code.sets[me];
  next_set all{};
  for (int i = 0; i < set.count; ++i) {
    all.add(characters_of(code.items[set.first + i], folds));
  }
  if (set.negative) {
    all.invert();
  }
  return all;
}

} // namespace notre::detail

#endif
