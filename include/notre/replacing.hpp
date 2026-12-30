#ifndef NOTRE_REPLACING_HPP
#define NOTRE_REPLACING_HPP

#include "cursor.hpp"
#include "regex_builder.hpp"
#include "regular_expression.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <string_view>
#include <type_traits>
#include <utility>
#endif

// Puts a new text in the place of each match. It can have groups of the match
// in it, as in "$2 $1", and is read while compiling, as a pattern is.

namespace notre {
namespace detail {

/// A group in a new text, and how many units come before it.
struct insertion {
  int group;
  int at;
};

/// A new text of Size characters, written in units of the subject.
template <typename CharT, int Size> struct new_text {
  CharT units[(4 * Size) + 1]{};
  insertion groups[(Size / 2) + 1]{};
  int size = 0;       ///< how many units it has
  int count = 0;      ///< how many groups it has
  int problem = none; ///< where the first mistake is
  bool fits = true;   ///< whether its characters can be written in such units

  constexpr void add_unit(char32_t unit) {
    units[size] = static_cast<CharT>(unit);
    ++size;
  }

  constexpr void add(char32_t c) {
    if constexpr (ctll::detail::is_utf8<CharT>) {
      char encoded[4]{};
      const char *const end = ctll::detail::encode_utf8(c, encoded);
      for (const char *unit = encoded; unit != end; ++unit) {
        add_unit(static_cast<unsigned char>(*unit));
      }
    } else if constexpr (sizeof(CharT) == 2) {
      if (c > 0xFFFF) {
        add_unit(0xD7C0 + (c >> 10U));
        c = 0xDC00 + (c & 0x3FFU);
      }
      add_unit(c);
    } else if constexpr (sizeof(CharT) == 1) {
      // For MSVC 14.29, 0xE4 would be a char of 228 while compiling.
      fits = fits && c <= 0xFF;
      units[size] =
          static_cast<CharT>(static_cast<int>(c) - (c > 0x7F ? 0x100 : 0));
      ++size;
    } else {
      add_unit(c);
    }
  }
};

/// Gives the number of the group with a name, or none.
constexpr int find_group(const program &code, std::u32string_view name) {
  for (int i = 0; i < code.count.nodes; ++i) {
    const node &me = code.nodes[i];
    if (me.kind == part::group && me.b != none && name == code.units + me.b) {
      return me.a;
    }
  }
  return none;
}

/// Reads what is behind a $: the number or the name of a group. Both can be in
/// braces, and a name in <> too.
constexpr int read_group(cursor &in, const program &code) {
  if (in.take(U'&')) {
    return 0;
  }
  const bool in_braces = in.take(U'{');
  const bool in_angles = !in_braces && in.take(U'<');
  const int begin = in.at;
  int number = in_angles ? none : read_number(in);
  if (number == none) {
    while (is_word(in.peek())) {
      ++in.at;
    }
    const auto length = static_cast<size_t>(in.at - begin);
    number = find_group(code, {in.text + begin, length});
  }
  if (number == none || number > code.count.groups) {
    in.fail("there is no such group", in.at - begin);
  } else if (in_braces || in_angles) {
    in.need(in_braces ? U'}' : U'>', "the group has to end here");
  }
  return number;
}

/// Reads a new text for a pattern.
template <typename CharT, int Size>
constexpr auto read_new_text(const char32_t *text, int size,
                             const program &code) {
  new_text<CharT, Size> made{};
  cursor in{text, size, 0, none, nullptr};
  while (!in.ended()) {
    if (in.take(U'$') && in.peek() != U'$') {
      made.groups[made.count] = {read_group(in, code), made.size};
      ++made.count;
    } else {
      made.add(in.peek());
      ++in.at;
    }
  }
  made.problem = in.problem;
  return made;
}

/// The new text of a call, for a subject with such characters.
template <typename RE, NOTRE_REGEX_TEMPLATE_COPY_TYPE text, typename CharT>
struct new_text_for {
  static constexpr int size = static_cast<int>(text.size());
  static constexpr auto made = read_new_text<CharT, size>(
      text.begin(), size, pattern_of<RE>::table.view());

  // Without a mistake, this is the only place that has a definition.
  static_assert(problem_at_position<static_cast<size_t>(made.problem)>{});
  static_assert(made.problem == none && text.correct(),
                "notre: the new text of replace_all has a mistake. The N in "
                "problem_at_position<N> above is its place. Behind a $ comes a "
                "group of the pattern, as in $1, ${1}, $name or $&, or a "
                "second $.");
  static_assert(made.fits,
                "notre: the new text of replace_all has a character that is "
                "too large for the characters of the subject");
};

template <typename String, typename It>
constexpr void add_text(String &all, const captured_text<It> &text) {
  if (!text) {
    return;
  }
  if constexpr (is_utf8<It>) {
    all.append(text.to_view());
  } else {
    all.append(text.begin(), text.end());
  }
}

/// Finds group I of a new text. The groups of a match are in the piece of the
/// subject before it.
template <const auto &Text, size_t I, typename Piece, typename It>
constexpr captured_text<It> find_inserted(const Piece &before,
                                          const captured_text<It> &match) {
  constexpr int group = Text.groups[I].group;
  if constexpr (group > 0) {
    return before.template get<static_cast<size_t>(group)>();
  } else {
    return match;
  }
}

/// Adds a new text to all that comes before it.
template <const auto &Text, typename String, typename Piece, typename It,
          size_t... Is>
constexpr void add_new_text(String &all, const Piece &before,
                            const captured_text<It> &match,
                            std::index_sequence<Is...>) {
  const captured_text<It> groups[]{find_inserted<Text, Is>(before, match)...,
                                   {}};
  int from = 0;
  for (int i = 0; i < Text.count; ++i) {
    const int to = Text.groups[i].at;
    all.append(Text.units + from, static_cast<size_t>(to - from));
    add_text(all, groups[i]);
    from = to;
  }
  all.append(Text.units + from, static_cast<size_t>(Text.size - from));
}

/// Puts the pieces between the matches together, with a new text between them.
template <typename RE, NOTRE_REGEX_TEMPLATE_COPY_TYPE text, typename Pieces>
constexpr auto put_together(const Pieces &pieces) {
  auto next = pieces.begin();
  using piece_type = std::decay_t<decltype(*next)>;
  using char_type = typename piece_type::char_type;
  using made = new_text_for<RE, text, char_type>;
  using iterator = decltype(std::declval<const piece_type &>().begin());
  std::basic_string<char_type> all; // needs #include <string>
  while (true) {
    const piece_type piece = *next;
    add_text(all, piece);
    ++next;
    if (next == pieces.end()) {
      return all;
    }
    const captured_text<iterator> match(
        group_state<iterator>{piece.end(), (*next).begin(), 1});
    add_new_text<made::made>(
        all, piece, match,
        std::make_index_sequence<static_cast<size_t>(made::made.count)>());
  }
}

/// A pattern and a new text as an object. It can be called with everything that
/// split takes.
template <typename RE, NOTRE_REGEX_TEMPLATE_COPY_TYPE text, typename Modifier>
struct replacer {
  template <typename... Subject>
  constexpr auto operator()(Subject &&...subject) const {
    using pieces = regular_expression<RE, split_method, Modifier>;
    return put_together<RE, text>(
        pieces::exec(std::forward<Subject>(subject)...));
  }

  /// Pipes a subject into it.
  template <typename Subject>
  friend constexpr auto operator|(Subject &&subject, const replacer &me) {
    return me(std::forward<Subject>(subject));
  }
};

} // namespace detail
} // namespace notre

#endif
