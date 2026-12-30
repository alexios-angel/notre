#include <forward_list>
#include <gtest/gtest.h>
#include <string_view>

#include <notre-unicode.hpp>

#include "check.hpp"

// \X takes what people take for one character. The rules for that are in
// PCRE2's manual.

static constexpr ctll::fixed_string cluster = "\\X";

/// How many characters the cluster at the begin of a text has.
static constexpr std::size_t count_first(std::u32string_view text) {
  return notre::starts_with<cluster>(text).size();
}

// An end of a line stays together, and other control characters stay alone.
CHECK(count_first(U"") == 0);
CHECK(count_first(U"\r\nx") == 2);
CHECK(count_first(U"\r\r") == 1);
CHECK(count_first(U"\n\u0301") == 1);
CHECK(count_first(U"\t\u200D") == 1);
CHECK(count_first(U"a\n") == 1);

// Marks and joiners belong to what is before them, if there is something.
CHECK(count_first(U"ab") == 1);
CHECK(count_first(U"e\u0301\u0302x") == 3);
CHECK(count_first(U"\u0301\u0302x") == 2);
CHECK(count_first(U"\u0BA8\u0BBFx") == 2);
CHECK(count_first(U"a\u200Db") == 2);

// U+0600 and its like belong to what is behind them.
CHECK(count_first(U"\u0600a\u0301") == 3);
CHECK(count_first(U"\u0600\u0600ab") == 3);
CHECK(count_first(U"\u0600\r") == 1);

// A syllable in Korean is made of up to three kinds of letters, or it is one
// character that some of them can follow.
CHECK(count_first(U"\u1100\u1100\u1161\u1161\u11A8\u11A8\u1161") == 6);
CHECK(count_first(U"\u1100\uAC00\u1161\u11A8\u1100") == 4);
CHECK(count_first(U"\u1100\uAC01\u11A8\u0301") == 4);
CHECK(count_first(U"\uAC00\uAC00") == 1);
CHECK(count_first(U"\uAC01\u1161") == 1);
CHECK(count_first(U"\u1100\u11A8") == 1);
CHECK(count_first(U"\u11A8\u1161") == 1);

// Pictures can be joined, and nothing else can.
CHECK(count_first(U"\U0001F468\U0001F3FDx") == 2);
CHECK(count_first(U"\U0001F468\u200D\U0001F469\u200D\U0001F467x") == 5);
CHECK(count_first(U"\U0001F468\uFE0F\u0301\u200D\U0001F469") == 5);
CHECK(count_first(U"\U0001F468\u200D\u200D\U0001F469") == 3);
CHECK(count_first(U"\U0001F468\u0903\u200D\U0001F469") == 3);
CHECK(count_first(U"\U0001F468\U0001F469") == 1);
CHECK(count_first(U"a\u200D\U0001F469") == 2);
CHECK(count_first(U"\U0001F468\u200Da") == 2);

// Two halves are a flag.
#define FRANCE U"\U0001F1EB\U0001F1F7"
#define GREECE U"\U0001F1EC\U0001F1F7"
#define JAPAN U"\U0001F1EF\U0001F1F5"
CHECK(count_first(FRANCE GREECE) == 2);
CHECK(count_first(U"\u0600" FRANCE GREECE) == 3);
CHECK(count_first(U"\U0001F1EB\u0301\U0001F1F7") == 2);

// PCRE2's manual allows both, but its table doesn't.
CHECK(count_first(FRANCE U"\u0301x") == 3);
CHECK(count_first(U"\u0600\U0001F600x") == 2);

// PCRE2 doesn't know that this is one letter.
CHECK(count_first(U"\u0915\u094D\u0937") == 2);

// Whether a half begins a flag depends on the ones before it.
static constexpr ctll::fixed_string behind_half = U"(?<=\U0001F1EB)\\X";
CHECK(notre::search<behind_half>(std::u32string_view(FRANCE JAPAN)).size() ==
      1);
static constexpr ctll::fixed_string behind_a_or_z =
    U"(?<=[\U0001F1E6\U0001F1FF])\\X";
CHECK(notre::search<behind_a_or_z>(std::u32string_view(U"\U0001F1E6" JAPAN))
          .size() == 1);
CHECK(notre::search<behind_a_or_z>(std::u32string_view(U"\U0001F1FF" JAPAN))
          .size() == 1);
static constexpr ctll::fixed_string behind_mark = U"(?<=\u0301)\\X";
CHECK(notre::search<behind_mark>(std::u32string_view(FRANCE U"\u0301" JAPAN)) ==
      std::u32string_view(JAPAN));

TEST(Clusters, KnowFlagsInAListThatOnlyGoesForward) {
  const std::u32string_view text = U"a" FRANCE GREECE JAPAN U"\u0301b";
  const std::forward_list<char32_t> letters(text.begin(), text.end());
  int count = 0;
  for (const auto &match : notre::search_all<cluster>(letters)) {
    static_cast<void>(match);
    ++count;
  }
  EXPECT_EQ(count, 5);
}

// A loop gives back one cluster after the other, but never a part of one.
MATCHES("\\X+\\X", std::u32string_view(FRANCE GREECE JAPAN));
MATCHES("\\X{3}", std::u32string_view(FRANCE GREECE JAPAN));
DIFFERS("\\X{2}", std::u32string_view(FRANCE GREECE JAPAN));
DIFFERS("\\X{4}", std::u32string_view(FRANCE GREECE JAPAN));
MATCHES("\\X*?b", std::u32string_view(U"e\u0301b"));
DIFFERS("\\X+\u0301", std::u32string_view(U"ae\u0301"));
DIFFERS("\\X++.", std::string_view("abc"));
MATCHES("(\\X)-\\1", std::u32string_view(U"e\u0301-e\u0301"));
MATCHES("\\X(?<=^\\X)b", std::u32string_view(U"e\u0301b"));

// Nothing is read behind the end of a text.
static constexpr char32_t letter[]{U'a'};
MATCHES("\\X+", std::u32string_view(letter, 1));

// A search knows that a cluster can be longer than one character.
static constexpr ctll::fixed_string before_b = "\\Xb";
CHECK(notre::search<before_b>(std::string_view("\r\nb")).size() == 3);
CHECK(notre::search<before_b>(std::string_view("0123456789012345\r\r\nb\n"))
          .size() == 3);
static constexpr ctll::fixed_string before_ab = "\\Xa?b";
CHECK(notre::search<before_ab>(std::string_view("0123456789012345\r\nab"))
          .size() == 4);

// A byte is a character, and in UTF-8 some of them together are one.
MATCHES("\\X", std::string_view("\r\n"));
DIFFERS("\\X", std::string_view("e\xCC\x81"));
#if defined(__cpp_char8_t) && __cpp_char8_t >= 201811
MATCHES("\\X", std::u8string_view(u8"e\u0301"));
MATCHES("\\X\\X", std::u8string_view(u8"\U0001F1EB\U0001F1F7\u0301\r\n"));
#endif
