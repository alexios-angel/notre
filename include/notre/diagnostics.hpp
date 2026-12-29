#ifndef NOTRE_DIAGNOSTICS_HPP
#define NOTRE_DIAGNOSTICS_HPP

#include "pcre_parser.hpp"
#include "source_position.hpp"
#include "utility.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <array>
#include <cstddef>
#include <string_view>
#endif

// Says what is wrong with a pattern. To match with such a pattern is an error
// of the compiler, but these give a value or a text:
//
//   notre::valid<"a(b|c">                // false
//   notre::error_info<"a(b|c">().column  // 6
//   notre::error_message<"a(b|c">()      // what follows
//
//   notre: regex syntax error at position 5 (line 1, column 6)
//     a(b|c
//          ^ a ) is missing

namespace notre {

/// What can be wrong with a pattern.
NOTRE_EXPORT enum class error_kind : unsigned char { none, syntax };

NOTRE_EXPORT constexpr std::string_view to_string(error_kind kind) noexcept {
  return kind == error_kind::none ? "none" : "syntax error";
}

/// What is wrong with a pattern, and where. Lines and columns begin with 1.
NOTRE_EXPORT struct error_info_t {
  error_kind kind = error_kind::none;
  size_t position = 0;
  size_t line = 1;
  size_t column = 1;
  std::string_view reason;

  constexpr bool ok() const noexcept { return kind == error_kind::none; }
};

namespace detail {

/// Writes text to a place, or only counts its characters when there is none.
struct writer {
  char *to = nullptr;
  size_t size = 0;

  constexpr void put(char c) {
    if (to != nullptr) {
      to[size] = c;
    }
    ++size;
  }

  constexpr void put(std::string_view text) {
    for (const char c : text) {
      put(c);
    }
  }

  constexpr void put(size_t number, size_t base = 10) {
    size_t unit = 1;
    while (number / unit >= base) {
      unit *= base;
    }
    for (; unit != 0; unit /= base) {
      put("0123456789abcdef"[number / unit % base]);
    }
  }

  constexpr void put(int number) { put(static_cast<size_t>(number)); }

  /// Writes characters, texts and numbers, one behind the other.
  template <typename... Ts> constexpr void put_all(const Ts &...all) {
    (put(all), ...);
  }

  /// Writes a character in UTF-8.
  constexpr void put_encoded(char32_t c) {
    char units[4]{};
    const char *end = ctll::detail::encode_utf8(c, units);
    put(std::string_view(units, static_cast<size_t>(end - units)));
  }
};

template <void (*Write)(writer &)> constexpr auto make_text() {
  constexpr size_t size = [] {
    writer out;
    Write(out);
    return out.size;
  }();
  std::array<char, size + 1> text{};
  writer out{text.data()};
  Write(out);
  return text;
}

/// What a function writes, as a part of the program.
template <void (*Write)(writer &)>
inline constexpr auto text_of = make_text<Write>();

/// Whether each unit of a text is a byte of UTF-8, and not a character.
constexpr bool has_utf8_units(std::u32string_view text) {
  while (!text.empty()) {
    const size_t units =
        ctll::detail::decode_utf8(text.data(), text.size()).units;
    if (units == 0) {
      return false;
    }
    text.remove_prefix(units);
  }
  return true;
}

/// Shows the line of a mistake, and what is wrong below its place. Of a long
/// line it shows only what is near.
constexpr void write_place(writer &out, std::u32string_view text, size_t place,
                           std::string_view reason) {
  const bool in_utf8 = has_utf8_units(text);
  // Only the first unit of a character has a width.
  const auto width = [in_utf8](char32_t unit) {
    return in_utf8 && (unit & 0xC0U) == 0x80U ? 0 : 1;
  };
  int before = 0;
  size_t i = place;
  for (; i > 0 && text[i - 1] != U'\n' && before < 60; --i) {
    before += width(text[i - 1]);
  }
  out.put("\n  ");
  for (int shown = 0; i < text.size() && text[i] != U'\n'; ++i) {
    shown += width(text[i]);
    if (shown > 72) {
      break;
    }
    const char32_t unit = text[i] < U' ' ? U' ' : text[i];
    if (in_utf8) {
      out.put(static_cast<char>(unit));
    } else {
      out.put_encoded(unit);
    }
  }
  out.put("\n  ");
  for (; before > 0; --before) {
    out.put(' ');
  }
  out.put_all("^ ", reason);
}

constexpr void write_problem(writer &out, std::u32string_view text,
                             size_t place, std::string_view reason) {
  const source_position at = find_position(text, place);
  out.put_all("notre: regex syntax error at position ", at.offset, " (line ",
              at.line, ", column ", at.column, ")");
  write_place(out, text, at.offset, reason);
}

template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input>
constexpr void write_problem_of(writer &out) {
  using found = outcome<input>;
  if constexpr (!found::is_correct) {
    write_problem(out, input, found::position, found::reason);
  }
}

} // namespace detail

/// Whether a pattern has no mistake.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE pattern>
constexpr bool valid = detail::outcome<pattern>::is_correct;

/// Gives the first mistake of a pattern. It ignores its arguments, so a call of
/// match() can become one of this by a change of the name.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE pattern, typename... Subject>
constexpr error_info_t error_info(const Subject &...) noexcept {
  using found = detail::outcome<pattern>;
  if constexpr (found::is_correct) {
    return {};
  } else {
    const source_position at = detail::find_position(pattern, found::position);
    return {error_kind::syntax, at.offset, at.line, at.column, found::reason};
  }
}

/// Shows the first mistake of a pattern as a text, which is empty when there is
/// none. It ignores its arguments, too.
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE pattern, typename... Subject>
constexpr std::string_view error_message(const Subject &...) noexcept {
  const auto &text = detail::text_of<detail::write_problem_of<pattern>>;
  return {text.data(), text.size() - 1};
}

} // namespace notre

#endif
