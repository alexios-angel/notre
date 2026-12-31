#include "check.hpp"
#include <notre.hpp>

using namespace notre::test_literals;

#if !NOTRE_CNTTP_COMPILER_CHECK
#define NOTRE_TEST(pattern) (pattern##_notre_test)
#else

template <typename...> struct identify_me;

template <ctll::fixed_string input> constexpr bool test() {
  constexpr auto _input = input;

  using tmp = typename ctll::parser<notre::pcre, _input, notre::pcre_actions>::
      template output<notre::pcre_context<>>;
  // static_assert(tmp(), "Regular Expression contains syntax error.");
  // using re = decltype(front(typename tmp::output_type::stack_type()));
  // identify_me<typename tmp::output_type::stack_type> i;
  ////return notre::regular_expression(re());
  return tmp();
}

#define NOTRE_TEST(pattern) test<pattern>()
#endif

// basics
CHECK(NOTRE_TEST("(?)")); // as in PCRE2; CTRE refuses it
CHECK(NOTRE_TEST("(?i)"));
CHECK(NOTRE_TEST("(?ic)"));
CHECK(NOTRE_TEST("(?icsm)"));

// after
CHECK(NOTRE_TEST("(?i)x"));
CHECK(NOTRE_TEST("(?ic)x"));
CHECK(NOTRE_TEST("(?icsm)x"));

// before
CHECK(NOTRE_TEST("y(?i)"));
CHECK(NOTRE_TEST("y(?ic)"));
CHECK(NOTRE_TEST("y(?icsm)"));

CHECK(NOTRE_TEST("(?i)Tom|Sawyer|Huckleberry|Finn"));

// Functions take options, too. The last one holds.
static constexpr ctll::fixed_string letters = "a.b";

CHECK(notre::match<letters, notre::case_insensitive>("A\nB"));
CHECK(notre::match<letters, notre::ci, notre::singleline>("A\nB"));
CHECK(!notre::match<letters, notre::ci, notre::cs>("A\nB"));
CHECK(notre::match<letters, notre::cs, notre::ci>("A\nB"));
CHECK(!notre::match<letters, notre::multiline>("a\nb"));
CHECK(!notre::multiline_match<letters>("a\nb"));
CHECK(notre::multiline_match<letters, notre::singleline>("a\nb"));

// Each function has a twin for texts with lines. There . takes no line end, and
// ^ and $ are the begin and the end of a line.
static constexpr ctll::fixed_string line = "^.+$";
static constexpr ctll::fixed_string second = "^b";
static constexpr ctll::fixed_string at_end = "b$";
static constexpr std::string_view text = "a\nb";

CHECK(notre::match<line>(text));
CHECK(!notre::multiline_match<line>(text));
CHECK(notre::search<line>(text) == text);
CHECK(notre::multiline_search<line>(text) == "a");
CHECK(notre::starts_with<line>(text) == text);
CHECK(notre::multiline_starts_with<line>(text) == "a");
CHECK(!notre::multiline_starts_with<second>(text));
CHECK(*notre::search_all<line>(text).begin() == text);
CHECK(*notre::multiline_search_all<line>(text).begin() == "a");
CHECK(*notre::multiline_search_all<second>(text).begin() == "b");
CHECK(notre::count<line>(text) == 1);
CHECK(notre::multiline_count<line>(text) == 2);
CHECK(*notre::split<second>(text).begin() == text);
CHECK(*notre::multiline_split<second>(text).begin() == "a\n");
CHECK(*notre::tokenize<line>(text).begin() == text);
CHECK(*notre::multiline_tokenize<line>(text).begin() == "a");
CHECK(*notre::iterator<line>(text) == text);
CHECK(*notre::multiline_iterator<line>(text) == "a");

// So do the members of a pattern.
constexpr auto of_line = notre::re<line>();
CHECK(of_line.match(text));
CHECK(of_line.starts_with(text) == text);
CHECK(*of_line.range(text).begin() == text);
CHECK(of_line.count(text) == 1);
CHECK(*of_line.tokenize(text).begin() == text);
CHECK(*of_line.iterator(text) == text);
CHECK(*notre::re<second>().split(text).begin() == text);
CHECK(notre::re<at_end>().tokenize(text).begin() == notre::sentinel);

// The old names of search_all
#ifdef _MSC_VER
#pragma warning(disable : 4996)
#else
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
CHECK(*notre::range<line>(text).begin() == text);
CHECK(*notre::range<at_end>(text).begin() == "b");
CHECK(*notre::multiline_range<line>(text).begin() == "a");
CHECK(*notre::multiline_range<second>(text).begin() == "b");
