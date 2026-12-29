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

#else

CHECK(true); // There is no char8_t to decode.

#endif
