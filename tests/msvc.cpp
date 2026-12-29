#include "check.hpp"
#include <notre.hpp>
#include <string_view>

using namespace std::string_view_literals;

static inline constexpr auto pattern1 = ctll::fixed_string{"^[\\x30-\\x39]+?$"};
static inline constexpr auto pattern2 = ctll::fixed_string{""};

CHECK(notre::re<pattern1>().match("123456789"sv));
CHECK(notre::re<pattern2>().match(""sv));

template <auto &ptn> constexpr bool re() {
#if NOTRE_CNTTP_COMPILER_CHECK
  constexpr auto _ptn = ptn;
#else
  constexpr auto &_ptn = ptn;
#endif
  return ctll::parser<notre::pcre, _ptn, notre::pcre_actions>::
      template correct_with<notre::pcre_context<>>;
}

CHECK(re<pattern2>());

static inline constexpr ctll::fixed_string pat = "hello";

template <auto &ptn> constexpr bool re2() {
#if NOTRE_CNTTP_COMPILER_CHECK
  constexpr auto _ptn = ptn;
#else
  constexpr auto &_ptn = ptn;
#endif
  return ctll::parser<notre::pcre, _ptn, notre::pcre_actions>::
      template correct_with<notre::pcre_context<>>;
}

CHECK(re<pat>());

CHECK(notre::re<pat>().match("hello"sv));

CHECK(notre::match<pat>("hello"sv));
