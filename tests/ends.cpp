#include <notre.hpp>

#include <string_view>

#include "check.hpp"

// A match ends where its text ends, and an empty one is found once at a place.
// The compiler refuses a constant that reads outside of an array or goes on for
// ever, so a CHECK notices both.

static constexpr ctll::fixed_string any_number = "a*";

template <typename Range> constexpr int count(const Range &range) {
  int all = 0;
  for ([[maybe_unused]] const auto &part : range) {
    ++all;
  }
  return all;
}

// A text that doesn't begin with a match has an empty one in front.
CHECK(count(notre::search_all<any_number>("b")) == 2);
CHECK(count(notre::split<any_number>("b")) == 3);

#ifdef NOTRE_ENABLE_UTF8_RANGE

/// An array with nothing behind it, not even a zero.
template <std::size_t Size>
constexpr std::u8string_view all(const char8_t (&text)[Size]) {
  return {text, Size};
}

// The last character is the beginning of one.
static constexpr char8_t cut_off[]{'a', 'b', 0xF0};
CHECK(notre::match<".*">(all(cut_off)));
CHECK(notre::match<".*">(all(cut_off)).unit_size() == 3);

// The first ones are the end of one, and have no beginning.
static constexpr char8_t headless[]{0x80, 0x80, 'x'};
CHECK(notre::search<"\\bx">(all(headless)));
CHECK(notre::search<"\\bx">(all(headless)).data() == headless + 2);
static constexpr char8_t headless_b[]{0x80, 'b'};
CHECK(!notre::search<"(?<=a)b">(all(headless_b)));
CHECK(!notre::multiline_search<"^b">(all(headless_b)));

// A view into a longer text.
static constexpr char8_t longer[]{'m', 'y', '.', 's', 'i', 't', 'e',
                                  '.', 'd', 'e', ' ', '@', '@'};
constexpr auto domain = notre::match<R"(^[\S\s]*?([^\.]+\.[^\.]+)$)">(
    std::u8string_view(longer, 10));
CHECK(domain);
CHECK(domain.unit_size() == 10);
CHECK(domain.get<1>().unit_size() == 7);
CHECK(domain.get<1>().data() == longer + 3);

#endif
