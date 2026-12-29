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
