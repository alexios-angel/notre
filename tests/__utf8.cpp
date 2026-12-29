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
CHECK(same(u8"\xC2\x80z", U"\x80z"));
CHECK(same(u8"\x80z", U"\uFFFDz"));
CHECK(same(u8"\xFFz", U"\uFFFDz"));
CHECK(same(u8"\xC4\xFFz", U"\uFFFDz"));
CHECK(same(u8"\xE1\xFF\x80z", U"\uFFFDz"));
CHECK(same(u8"\xE1\x80\xFFz", U"\uFFFDz"));
CHECK(same(u8"\xF1\xFF\x80\x80z", U"\uFFFDz"));
CHECK(same(u8"\xF1\x80\xFF\x80z", U"\uFFFDz"));
CHECK(same(u8"\xF1\x80\x80\xFFz", U"\uFFFDz"));
CHECK(same(u8"a\xC4", U"a\uFFFD"));
CHECK(same(u8"a\xE1\x80", U"a\uFFFD"));
CHECK(same(u8"a\xF1\x80\x80", U"a\uFFFD"));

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
