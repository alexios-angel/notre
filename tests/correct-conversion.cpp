#include <notre.hpp>

#include <gtest/gtest.h>
#include <string>

static constexpr auto pattern = ctll::fixed_string{".*"};

TEST(Conversion, GivesAString) {
  const std::string text{"a\ta\nc\td"};
  const std::string by_braces{notre::re<pattern>().match(text).get<0>()};
  const std::string by_parentheses(notre::re<pattern>().match(text).get<0>());
  EXPECT_EQ(by_braces, text);
  EXPECT_EQ(by_parentheses, text);
}
