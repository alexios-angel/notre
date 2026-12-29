#include <notre.hpp>

#include <string>

#include "check.hpp"

static constexpr auto pattern = ctll::fixed_string{".*"};

static bool converts() {
  const std::string text{"a\ta\nc\td"};
  const std::string by_braces{notre::re<pattern>().match(text).get<0>()};
  const std::string by_parentheses(notre::re<pattern>().match(text).get<0>());
  return by_braces == text && by_parentheses == text;
}

CHECK_RUNNING(converts());
