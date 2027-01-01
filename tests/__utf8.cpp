#include <notre/utf8.hpp>

#include "check.hpp"
#include <gtest/gtest.h>
#include <notre.hpp>

#ifdef NOTRE_ENABLE_UTF8_RANGE

constexpr bool same(std::u8string_view encoded, std::u32string_view expected) {
  auto text = notre::utf8_range(encoded);
  auto at = text.begin();
  for (const char32_t letter : expected) {
    if (at == text.end() || *at != letter)
      return false;
    ++at;
  }
  return at == text.end();
}

#define SAME(text) CHECK(same(u8##text, U##text))

SAME("test");
SAME("ěščř");
SAME("Г");
SAME("Гa");
SAME("Гa😀");
SAME("Гa😀ᦉ");
SAME("Гa😀ᦉ🜇aa");
SAME("\u07FF\u0800\uFFFF\U00010000\U0010FFFF"); // where a length begins or ends

// Units with which no character begins, that don't belong to the one before
// them, or that are missing at the end. Each piece of a character is one
// U+FFFD, and what comes behind it isn't lost.
CHECK(same(utf8_units<0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xFF, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xC4, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xC4, 0xFF, 'z'>, U"\uFFFD\uFFFDz"));
CHECK(same(utf8_units<0xE1, 'y', 'z'>, U"\uFFFDyz"));
CHECK(same(utf8_units<0xE1, 0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xE1, 0x80, 0xC3, 0xA9>, U"\uFFFD\u00E9"));
CHECK(same(utf8_units<0xF1, 'x', 'y', 'z'>, U"\uFFFDxyz"));
CHECK(same(utf8_units<0xF1, 0x80, 'y', 'z'>, U"\uFFFDyz"));
CHECK(same(utf8_units<0xF1, 0x80, 0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<'a', 0xC4>, U"a\uFFFD"));
CHECK(same(utf8_units<'a', 0xE1>, U"a\uFFFD"));
CHECK(same(utf8_units<'a', 0xE1, 0x80>, U"a\uFFFD"));
CHECK(same(utf8_units<'a', 0xF1>, U"a\uFFFD"));
CHECK(same(utf8_units<'a', 0xF1, 0x80, 0x80>, U"a\uFFFD"));

// The first and the last characters with two, three and four units, and those
// beside the halves of pairs in UTF-16. What is longer than it has to be, a
// half of a pair, or too large is wrong from its second unit on.
CHECK(same(utf8_units<0xC2, 0x80>, U"\x80"));
CHECK(same(utf8_units<0xE0, 0xA0, 0x80>, U"\u0800"));
CHECK(same(utf8_units<0xED, 0x9F, 0xBF>, U"\uD7FF"));
CHECK(same(utf8_units<0xEE, 0x80, 0x80>, U"\uE000"));
CHECK(same(utf8_units<0xF0, 0x90, 0x80, 0x80>, U"\U00010000"));
CHECK(same(utf8_units<0xF4, 0x8F, 0xBF, 0xBF>, U"\U0010FFFF"));
CHECK(same(utf8_units<0xC0, 0xAF>, U"\uFFFD\uFFFD")); // not a slash
CHECK(same(utf8_units<0xC1, 0xBF>, U"\uFFFD\uFFFD"));
CHECK(same(utf8_units<0xE0, 0x9F, 0xBF>, U"\uFFFD\uFFFD\uFFFD"));
CHECK(same(utf8_units<0xED, 0xA0, 0x80>, U"\uFFFD\uFFFD\uFFFD"));
CHECK(same(utf8_units<0xED, 0xBF, 0xBF>, U"\uFFFD\uFFFD\uFFFD"));
CHECK(same(utf8_units<0xF0, 0x8F, 0xBF, 0xBF>, U"\uFFFD\uFFFD\uFFFD\uFFFD"));
CHECK(same(utf8_units<0xF4, 0x90, 0x80, 0x80>, U"\uFFFD\uFFFD\uFFFD\uFFFD"));
CHECK(same(utf8_units<0xF5, 0x80, 0x80, 0x80>, U"\uFFFD\uFFFD\uFFFD\uFFFD"));

constexpr bool goes_back() {
  const notre::utf8_range text(u8"Гa😀ᦉ");
  auto at = text.begin() + 3;
  return *at == U'ᦉ' && *--at == U'😀' && *at-- == U'😀' && *at++ == U'a' &&
         *at == U'😀' && *(at - 2) == U'Г' && at + 2 == text.end();
}

CHECK(goes_back());

static constexpr ctll::fixed_string not_a_bracket = "[^()]";

/// A match is compared by its units, not by its characters.
constexpr bool compares_units() {
  constexpr std::u8string_view accented = u8"é";
  const notre::utf8_range text(u8"(é)");
  const auto match = notre::search<not_a_bracket>(text.begin(), text.end());
  return match == accented && !(match.get<0>() != accented) &&
         match <= accented && accented <= match;
}

CHECK(compares_units());

/// Whether steps back come to all places where steps have been.
constexpr bool undoes_steps(std::u8string_view encoded) {
  const notre::utf8_range text(encoded);
  const char8_t *places[8]{};
  int steps = 0;
  auto at = text.begin();
  for (; at != text.end(); ++at) {
    places[steps] = at;
    ++steps;
  }
  while (steps > 0) {
    --steps;
    at.step_back(text.begin());
    if (at != places[steps]) {
      return false;
    }
  }
  return at == text.begin();
}

CHECK(undoes_steps(u8"aГ😀ᦉ"));
CHECK(undoes_steps(utf8_units<0x80, 0x80, 0xE1, 0x80, 'z', 0xF1, 0x80>));

TEST(Utf8, StepsBackUndoAllSteps) {
  // the first and the last unit of each kind
  constexpr unsigned char kinds[]{'a',  0x7F, 0x80, 0x8F, 0x90, 0x9F, 0xA0,
                                  0xBF, 0xC1, 0xC2, 0xDF, 0xE0, 0xE1, 0xED,
                                  0xEF, 0xF0, 0xF1, 0xF4, 0xF5, 0xFF};
  constexpr unsigned count = sizeof(kinds);
  for (unsigned i = 0; i < count * count * count * count; ++i) {
    char8_t text[5]{};
    unsigned rest = i;
    for (char8_t &unit : text) {
      unit = kinds[rest % count];
      rest /= count;
    }
    ASSERT_TRUE(undoes_steps({text, 5})) << "text " << i;
  }
}

constexpr bool compares() {
  constexpr const char8_t *text = u8"ab";
  constexpr notre::utf8_iterator::sentinel end{};
  const notre::utf8_iterator first{text, text + 2};
  const notre::utf8_iterator same = first;
  const notre::utf8_iterator last = first + 2;
  return first == same && !(first != same) && first != last &&
         !(first == last) && first == text && text == first &&
         !(first != text) && !(text != first) && last != text && text != last &&
         last == end && end == last && !(last != end) && !(end != last) &&
         first != end && end != first && !(first == end) && !(end == first) &&
         text + 2 == end && end == text + 2 && text != end && end != text;
}

CHECK(compares());

#else

CHECK(true); // There is no char8_t to decode.

#endif
