#include <array>
#include <cstdlib>
#include <deque>
#include <gtest/gtest.h>
#include <iterator>
#include <list>
#include <new>
#include <notre.hpp>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"

// A std::deque has its text in pieces, which begin anywhere in memory. What a
// match in it says has to be right nevertheless. A std::deque can't be a
// constant, so most of this is asked of a text in two arrays: then the compiler
// sees each step outside of them.

using namespace std::string_view_literals;

// GCC 9 warns when a name in notre hides one outside of all namespaces.
namespace pieces {

struct one_piece {
  char all[10];
  constexpr const char &at(std::ptrdiff_t n) const { return all[n]; }
};
struct two_pieces {
  char first[4];
  char second[6];
  constexpr const char &at(std::ptrdiff_t n) const {
    return n < 4 ? first[n] : second[n - 4];
  }
};

/// A place in one of them.
template <typename Text> struct place {
  using iterator_category = std::random_access_iterator_tag;
#ifdef __cpp_lib_concepts
  using iterator_concept = std::conditional_t<std::is_same_v<Text, one_piece>,
                                              std::contiguous_iterator_tag,
                                              std::random_access_iterator_tag>;
#endif
  using value_type = char;
  using difference_type = std::ptrdiff_t;
  using pointer = const char *;
  using reference = const char &;

  const Text *text = nullptr;
  difference_type at = 0;

  constexpr reference operator*() const { return text->at(at); }
  constexpr pointer operator->() const { return &**this; }
  constexpr reference operator[](difference_type n) const {
    return *(*this + n);
  }
  constexpr place &operator+=(difference_type n) {
    at += n;
    return *this;
  }
  constexpr place &operator-=(difference_type n) { return *this += -n; }
  constexpr place &operator++() { return *this += 1; }
  constexpr place &operator--() { return *this += -1; }
  constexpr place operator++(int) {
    const place before = *this;
    ++*this;
    return before;
  }
  constexpr place operator--(int) {
    const place before = *this;
    --*this;
    return before;
  }

  friend constexpr place operator+(place one, difference_type n) {
    return one += n;
  }
  friend constexpr place operator+(difference_type n, place one) {
    return one += n;
  }
  friend constexpr place operator-(place one, difference_type n) {
    return one -= n;
  }
  friend constexpr difference_type operator-(place one, place other) {
    return one.at - other.at;
  }
  friend constexpr bool operator==(place one, place other) {
    return one.at == other.at;
  }
  friend constexpr bool operator!=(place one, place other) {
    return one.at != other.at;
  }
  friend constexpr bool operator<(place one, place other) {
    return one.at < other.at;
  }
  friend constexpr bool operator>(place one, place other) {
    return one.at > other.at;
  }
  friend constexpr bool operator<=(place one, place other) {
    return one.at <= other.at;
  }
  friend constexpr bool operator>=(place one, place other) {
    return one.at >= other.at;
  }
};

static constexpr ctll::fixed_string number = "(-)?[0-9.]+|([a-f]+)";

/// The first number in a text.
template <typename Text> constexpr auto find_number(const Text &text) {
  return notre::search<number>(place<Text>{&text, 0}, place<Text>{&text, 10});
}

static constexpr two_pieces whole{{' ', '1', '2', '3'},
                                  {'4', '5', ' ', ' ', ' ', ' '}};
static constexpr auto found = find_number(whole);

// Equal

CHECK(found.size() == 5);
CHECK(found == "12345");
CHECK("12345" == found);
CHECK(!(found == "1234"));
CHECK(!(found == "12345a"));
CHECK(!(found == "12346"));
CHECK(!(found == ""));
CHECK(found != "1234");
CHECK("12345a" != found);
CHECK(!(found != "12345"));
CHECK(found.get<0>() == "12345");
CHECK(found.get<0>() != "12340" && found.get<0>() != "12346");
CHECK(!(found.get<0>() != "12345"));

// In order

CHECK(found < "12346"sv && "12344"sv < found);
CHECK(found < "12345a"sv && "1234"sv < found && ""sv < found);
CHECK(!(found < "12345"sv) && !("12345"sv < found));
CHECK(!(found < "1234"sv) && !("12345a"sv < found));
CHECK(found > "12344"sv && "12346"sv > found);
CHECK(!(found > "12345"sv) && !("12345"sv > found));
CHECK(found <= "12345"sv && "12345"sv <= found);
CHECK(!(found <= "12344"sv) && !("12346"sv <= found));
CHECK(found >= "12345"sv && "12345"sv >= found);
CHECK(!(found >= "12346"sv) && !("12344"sv >= found));

// A group that isn't there has no text, and is neither like one nor unlike it.
CHECK(!found.get<1>() && found.get<1>().size() == 0);
CHECK(!(found.get<1>() == "") && !(found.get<1>() != "1"));
CHECK(found.get<1>() < "1"sv && found.get<1>() <= ""sv);

// Numbers

CHECK(found.to_number() == 12345);
CHECK(found.to_number<long>(16) == 0x12345L);
CHECK(found.to_optional_number<unsigned>() == 12345U);
CHECK(found.get<1>().to_number() == 0);
CHECK(!found.get<1>().to_optional_number());

static constexpr two_pieces negative{{'-', '2', '1', '4'},
                                     {'7', '4', '8', '3', '6', '5'}};
CHECK(find_number(negative).to_number() == -214748365);
CHECK(find_number(negative).to_number<short>() == 0); // which has no such one
CHECK(find_number(negative).get<1>() == "-");
CHECK(find_number(negative).get<1>() < "-2"sv); // although a 2 comes behind it

static constexpr two_pieces letters{{' ', ' ', 'f', 'a'},
                                    {'c', 'e', ' ', ' ', ' ', ' '}};
CHECK(find_number(letters).get<2>().to_number(16) == 0xFACE);
CHECK(find_number(letters).to_number() == 0);

#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
#define HAS_FRACTIONS 1
static constexpr two_pieces fraction{{'-', '1', '2', '.'},
                                     {'6', '2', '5', ' ', ' ', ' '}};
CHECK(find_number(fraction).to_number<double>() == -12.625);
#endif

// Whose own text is in one piece can say so since C++20, and gets a view. C++17
// gives one to all who can't be told from it.
static constexpr one_piece array{{' ', '1', '2', '3', '4', '5'}};
CHECK(find_number(array).to_view() == "12345");
CHECK(find_number(array).data() == array.all + 1);
CHECK(find_number(array) == "12345");
CHECK(find_number(array).to_number() == 12345);

// What is known to lie in one piece is compared and printed as fast as a
// std::string_view. C++17 knows these, too.
template <typename It>
static constexpr bool is_known = notre::detail::is_one_piece<It>;
template <typename Text>
static constexpr bool has_known = is_known<typename Text::iterator> &&
                                  is_known<typename Text::const_iterator>;
CHECK(is_known<const char *>);
CHECK(has_known<std::string_view>);
CHECK(has_known<std::string>);
CHECK(has_known<std::wstring>);
CHECK(has_known<std::vector<char>>);
CHECK(has_known<std::array<char, 3>>);
CHECK(!is_known<std::deque<char>::const_iterator>);
CHECK(!is_known<std::string::const_reverse_iterator>);

// Of a reversed text a pointer would only go the wrong way.
CHECK(!notre::detail::has_pointer<std::string::const_reverse_iterator>);
CHECK(!notre::detail::has_pointer<std::reverse_iterator<const char *>>);

// A real one. Of GCC's library a piece has 512 characters, of clang's 4,096 and
// of Microsoft's 16.

static constexpr ctll::fixed_string digits = "[0-9.]+";
static constexpr ctll::fixed_string everything = ".+";

template <typename Text> static void has_right_answers() {
  std::string zeros(10000, '0');
  zeros += "42";
  const Text text(zeros.begin(), zeros.end());
  const auto match = notre::search<digits>(text);
  EXPECT_TRUE(match == zeros);
  EXPECT_TRUE(zeros == match);
  EXPECT_FALSE(match != zeros);
  EXPECT_TRUE(match < std::string_view(zeros + "0"));
  EXPECT_TRUE(match > std::string_view(zeros.substr(0, 9999) + "-"));
  EXPECT_EQ(match.to_number(), 42);
  EXPECT_EQ(match.to_string(), zeros);

  zeros.back() = '3';
  EXPECT_FALSE(match == zeros);
  EXPECT_TRUE(match != zeros);
  EXPECT_TRUE(match < std::string_view(zeros));
  EXPECT_FALSE(match >= std::string_view(zeros));
}

TEST(Pieces, AreOneTextInADeque) { has_right_answers<std::deque<char>>(); }
TEST(Pieces, AreOneTextInAList) { has_right_answers<std::list<char>>(); }

template <typename Text> static std::string print(std::string_view all) {
  const Text text(all.begin(), all.end());
  std::ostringstream out;
  out.width(static_cast<std::streamsize>(all.size()) + 2);
  out.fill('.');
  out << notre::search<digits>(text) << '|' << notre::search<digits>(text);
  return out.str();
}

TEST(Pieces, ArePrintedAsOneText) {
  const std::string sevens(10000, '7');
  EXPECT_EQ(print<std::deque<char>>(sevens), ".." + sevens + '|' + sevens);
  EXPECT_EQ(print<std::list<char>>("1.5"), "..1.5|1.5");
}

// From 0x80 on a char can be negative, but comes behind all of ASCII.
TEST(Pieces, HaveTheOrderOfAStringView) {
  const std::deque<char> text{'a', '\xE9'};
  const auto match = notre::search<number>(text.begin(), text.begin() + 1);
  const auto all = notre::search<everything>(text);
  EXPECT_TRUE(match < "b"sv);
  EXPECT_TRUE(all > "az"sv);
  EXPECT_TRUE("az"sv < all);
}

#ifdef HAS_FRACTIONS
TEST(Pieces, AreOneNumber) {
  const std::string_view half = "0.5000000000000000000000000000000000001";
  const std::deque<char> text(half.begin(), half.end());
  EXPECT_EQ(notre::search<digits>(text).to_number<double>(), 0.5);
  const std::string zeros = std::string(5000, '0') + "1.25";
  const std::deque<char> more(zeros.begin(), zeros.end());
  EXPECT_EQ(notre::search<digits>(more).to_number<float>(), 1.25F);
}
#endif

// A text in one piece isn't copied, neither for a stream nor for a number.
static int allocations = 0;

TEST(Pieces, AreNotCopiedWhenThereIsOne) {
  const std::string text = std::string(100, '0') + "42";
  const auto match = notre::search<digits>(text);
  std::ostream nowhere(nullptr);
  const int before = allocations;
  nowhere << match;
  const int read = match.to_number();
  EXPECT_EQ(allocations, before);
  EXPECT_EQ(read, 42);
}

} // namespace pieces

void *operator new(std::size_t size) {
  ++pieces::allocations;
  return std::malloc(size);
}
// The sanitizers have a form of their own for this one, which wouldn't fit to
// what is below.
void *operator new(std::size_t size, const std::nothrow_t &) noexcept {
  return operator new(size);
}
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t) noexcept { std::free(memory); }
