#include <notre/utf8.hpp>

#include "check.hpp"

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
// them, or that are missing at the end
CHECK(same(utf8_units<0xC2, 0x80, 'z'>, U"\x80z"));
CHECK(same(utf8_units<0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xFF, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xC4, 0xFF, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xE1, 0xFF, 0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xE1, 0x80, 0xFF, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xF1, 0xFF, 0x80, 0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xF1, 0x80, 0xFF, 0x80, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<0xF1, 0x80, 0x80, 0xFF, 'z'>, U"\uFFFDz"));
CHECK(same(utf8_units<'a', 0xC4>, U"a\uFFFD"));
CHECK(same(utf8_units<'a', 0xE1, 0x80>, U"a\uFFFD"));
CHECK(same(utf8_units<'a', 0xF1, 0x80, 0x80>, U"a\uFFFD"));

constexpr bool goes_back() {
  const notre::utf8_range text(u8"Гa😀ᦉ");
  auto at = text.begin() + 3;
  return *at == U'ᦉ' && *--at == U'😀' && *at-- == U'😀' && *at++ == U'a' &&
         *at == U'😀' && *(at - 2) == U'Г' && at + 2 == text.end();
}

CHECK(goes_back());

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
