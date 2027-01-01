#include <version>
// libc++ had std::format two versions before it said so. Clang 15 can't read
// the one that comes with GCC.
#if (defined(__cpp_lib_format) &&                                              \
     !(defined(__clang__) && __clang_major__ < 16)) ||                         \
    (_LIBCPP_VERSION >= 170000 && __cplusplus >= 202002L)

#include <notre-format.hpp>

#include <deque>
#include <gtest/gtest.h>
#include <list>
#include <string>
#include <string_view>

// std::format and std::print write what a match has found, as they write any
// other text.

constexpr auto find_room =
    notre::search<"room (?<number>\\d+)(?<letter>[a-z])?">;

TEST(Format, WritesAMatchAsItsText) {
  const auto room = find_room("in room 42");
  EXPECT_EQ(std::format("{}", room), "room 42");
  EXPECT_EQ(std::format("{:>9}|{:*<9}|{:.4}", room, room, room),
            "  room 42|room 42**|room");
}

TEST(Format, WritesGroups) {
  const auto room = find_room("in room 42b");
  EXPECT_EQ(std::format("{}{}", room.get<2>(), room.get<1>()), "b42");
  EXPECT_EQ(std::format("{:>4}", room.get<"number">()), "  42");
}

TEST(Format, WritesNothingWhereNothingIsFound) {
  EXPECT_EQ(std::format("[{}]", find_room("in a room")), "[]");
  EXPECT_EQ(std::format("[{:>2}]", find_room("room 1").get<"letter">()),
            "[  ]");
}

// A std::deque has its text in pieces, which begin anywhere in memory.
TEST(Format, TakesTextsInPieces) {
  const std::deque<char> digits(10000, '7');
  EXPECT_EQ(std::format("{}", notre::search<"\\d+">(digits)),
            std::string(10000, '7'));
  const std::list<char> word{'a', '4', '2'};
  EXPECT_EQ(std::format("{:>3}", notre::search<"\\d+">(word)), " 42");
}

TEST(Format, TakesWideTexts) {
  EXPECT_EQ(std::format(L"{:>3}", notre::search<"\\d+">(L"room 42")), L" 42");
}

#ifdef __cpp_lib_format_ranges
TEST(Format, ShowsWhatCannotBeSeen) {
  EXPECT_EQ(std::format("{:?}", notre::search<"\\s.">("a\tb")), R"("\tb")");
}

TEST(Format, WritesAllMatches) {
  EXPECT_EQ(std::format("{}", notre::search_all<"\\d+">("1, 22")),
            R"(["1", "22"])");
}
#endif

#endif
