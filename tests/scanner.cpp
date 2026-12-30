#include "check.hpp"
#include <notre.hpp>

#if NOTRE_CNTTP_COMPILER_CHECK

#include <deque>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <version> // behind notre, which has to know all this by itself

// A std::string is a row of bytes, too, and as fast to search as any other.
#if defined(__cpp_lib_ranges)
static_assert(notre::detail::is_row_of_bytes<std::string::const_iterator,
                                             std::string::const_iterator>());
#endif

static_assert(notre::detail::is_row_of_bytes<const char *, const char *>());
static_assert(
    !notre::detail::is_row_of_bytes<const wchar_t *, const wchar_t *>());

/// A text is cut into packs of the largest size that fits. The last one may
/// begin within the one before.
constexpr int begin_of_pack(std::u32string_view text, int pack) {
  const notre::detail::packed_text all{text.data(),
                                       static_cast<int>(text.size()), false};
  return pack < all.pack_count() ? all.get(pack).offset : -1;
}

CHECK(begin_of_pack(U"abc", 0) == 0);
CHECK(begin_of_pack(U"abc", 1) == 1);
CHECK(begin_of_pack(U"abc", 2) == -1);
CHECK(begin_of_pack(U"abcd", 1) == -1);
CHECK(begin_of_pack(U"abcdefghi", 1) == 1);

// When the test runs, letters are compared several at once, and long rows are
// gone through by fours. The end of a subject can be anywhere in between.

/// Counts the subjects that match although a bit of the text is another one.
/// It says -1 when the text itself doesn't match, or not with more behind it,
/// or when a shorter one does. Behind the end of that are the letters that it
/// lacks.
template <ctll::fixed_string Pattern> int count_similar(std::string_view text) {
  const std::string longer = std::string(text) + "~~~~~~~~";
  const bool is_right =
      notre::match<Pattern>(text) && notre::starts_with<Pattern>(longer);
  int count = is_right ? 0 : -1;
  for (size_t i = 0; i < text.size() && count >= 0; ++i) {
    for (int bit = 1; bit < 256; bit *= 2) {
      std::string other(text);
      other[i] = static_cast<char>(other[i] ^ bit);
      count += notre::match<Pattern>(other) ? 1 : 0;
    }
    count = notre::starts_with<Pattern>(text.substr(0, i)) ? -1 : count;
  }
  return count;
}

TEST(Scanner, Letters) {
  EXPECT_EQ(count_similar<"a">("a"), 0);
  EXPECT_EQ(count_similar<"ab">("ab"), 0);
  EXPECT_EQ(count_similar<"abc">("abc"), 0);
  EXPECT_EQ(count_similar<"abcd">("abcd"), 0);
  EXPECT_EQ(count_similar<"abcde">("abcde"), 0);
  EXPECT_EQ(count_similar<"abcdefg">("abcdefg"), 0);
  EXPECT_EQ(count_similar<"abcdefgh">("abcdefgh"), 0);
  EXPECT_EQ(count_similar<"abcdefghi">("abcdefghi"), 0);
  EXPECT_EQ(count_similar<"abcdefghijklmnop">("abcdefghijklmnop"), 0);
  EXPECT_EQ(count_similar<"abcdefghijklmnopq">("abcdefghijklmnopq"), 0);
  EXPECT_EQ(count_similar<"\\xE4\\xF6">("\xE4\xF6"), 0);
}

TEST(Scanner, BothCases) {
  EXPECT_EQ(count_similar<"(?i)a">("A"), 1);
  EXPECT_EQ(count_similar<"(?i)a1">("a1"), 1);
  EXPECT_EQ(count_similar<"(?i)a1@">("a1@"), 1);
  EXPECT_EQ(count_similar<"(?i)A-b\\[_c`dE\\{f">("a-B[_C`De{F"), 6);
  EXPECT_EQ(count_similar<"(?i)\\xE4z">("\xE4Z"), 1);
}

// one look at the length is enough for several parts, up to one that can take
// more or less
TEST(Scanner, OneLookAtTheLength) {
  EXPECT_EQ(count_similar<"ab\\dcd">("ab0cd"), 4);
  EXPECT_EQ(count_similar<"ab(\\d\\d)-(?:cd|ef)">("ab00-ef"), 8);
  EXPECT_EQ(count_similar<"(?:ab){3}c">("abababc"), 0);
  EXPECT_EQ(count_similar<"abc(?:de)?">("abcde"), -1);
  EXPECT_EQ(count_similar<"a\\d*bcd">("a1bcd"), 4);
  EXPECT_EQ(count_similar<"ab(?=cd)c[d]">("abcd"), 0);
  EXPECT_EQ(count_similar<"(?>ab|cd)e\\b">("abe"), 0);
}

/// Counts the characters that a pattern takes from rows of all lengths, with
/// something else behind them or nothing. The right sum is that of 0 to 9.
template <ctll::fixed_string Pattern> size_t sum_of_rows(std::string rest) {
  size_t sum = 0;
  for (size_t size = 0; size < 10; ++size) {
    const std::string all = std::string(size, 'e') + rest;
    sum += notre::starts_with<Pattern>(all).size();
  }
  return sum;
}

TEST(Scanner, Rows) {
  EXPECT_EQ(sum_of_rows<"[a-z]*">(""), 45U);
  EXPECT_EQ(sum_of_rows<"[a-z]*">("-"), 45U);
  EXPECT_EQ(sum_of_rows<"[a-z]*">("-ee"), 45U);
  EXPECT_EQ(sum_of_rows<"[a-z]*">("-eeeeee"), 45U);
  EXPECT_EQ(sum_of_rows<"[a-z]+">("--"), 45U);
  EXPECT_EQ(sum_of_rows<"[^-]*">("---"), 45U);
  EXPECT_EQ(sum_of_rows<"[^-]*">(""), 45U);
  EXPECT_EQ(sum_of_rows<"\\w*">("\xE4"), 45U);
  EXPECT_EQ(sum_of_rows<"e*">("-"), 45U);
  EXPECT_EQ(sum_of_rows<"(?:e|-\\d)*">("-eee"), 45U);
  EXPECT_EQ(sum_of_rows<"[a-z]{0,7}">("-"), 42U);
  EXPECT_EQ(sum_of_rows<"[a-z]{3,}">("-"), 42U);
}

// an either in a loop takes a whole row at once
CHECK(notre::match<"'(?:[^'\\\\]|\\\\.)*'">("'a \\'b\\' c\\\\'"));
CHECK(!notre::match<"'(?:[^'\\\\]|\\\\.)*'">("'a \\'b\\' c\\'"));
CHECK(notre::search<"(?:[ab]|cd)+">("cabcdba.").size() == 6);
CHECK(!notre::search<"^(?:[ab]|cd)+">("cab"));
CHECK(notre::search<"(?:[ab]|cd)+?">("xabcd").size() == 1);
CHECK(notre::search<"(?:[ab]|cd)*?c">("abcd").size() == 3);
CHECK(notre::search<"(?:[ab]|cd){2,}">("a.abcd").size() == 4);
CHECK(notre::search<"(?:[ab]|cd){2,}">("a.ab").size() == 2);
CHECK(notre::search<"(?:[ab]|cd)*bab">("cdabab").size() == 6);
CHECK(notre::search<"(?:[ab]|cd){0,2}">("abcd").size() == 2);
CHECK(notre::search<"(?:([ab])|cd)*">("abcdba").get<1>() == "a");
CHECK(notre::search<"(?:cd|[abc])*">("abcdcd.").size() == 6);

TEST(Scanner, CharactersBehindEachOther) {
  const std::string text = "abcdefghi";
  const std::deque<char> all(text.begin(), text.end());
  EXPECT_TRUE(notre::match<"abcdefghi">(all));
  EXPECT_FALSE(notre::match<"abcdefghj">(all));
  EXPECT_FALSE(notre::match<"abcdefghij">(all));
  EXPECT_TRUE(notre::match<"[a-i]+">(all));
  EXPECT_TRUE(notre::match<"(?i)ABCDEFGHI">(all));
  EXPECT_FALSE(notre::match<"[a-h]+">(all));
}

// wide characters
CHECK(notre::match<U"\u8A9E\u00E9ab[^c]{2}">(U"\u8A9E\u00E9ab\u8A9Ed"));
CHECK(!notre::match<U"\u8A9E\u00E9ab">(U"\u8A9E\u00E9a"));
CHECK(!notre::match<U"\u8A9Eab">(U"\u8A9Fab"));
CHECK(!notre::match<"\\x9Eab">(U"\u8A9Eab"));
CHECK(!notre::match<U"\u019Eab">(std::string_view("\x9E"
                                                  "ab")));
CHECK(!notre::match<U"\u019E">(std::string_view("\x9E")));
CHECK(notre::match<"[^a-c]+">(U"\u8A61\u8A62\u8A63\u8A64\u8A65xyz"));
CHECK(!notre::match<"[a-c]+">(U"\u8A61\u8A62"));

#endif
