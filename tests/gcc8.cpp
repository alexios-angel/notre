#include <notre.hpp>

#include <string_view>

#include "check.hpp"

[[maybe_unused]] static constexpr ctll::fixed_string pattern =
    "([0-9]++),([a-z]++)";

constexpr bool match(std::string_view text) noexcept {
#if NOTRE_CNTTP_COMPILER_CHECK
  return notre::match<"([0-9]++),([a-z]++)">(text);
#else
  return notre::match<pattern>(text);
#endif
}

CHECK(match("12,ab"));
CHECK(!match("ab,12"));
