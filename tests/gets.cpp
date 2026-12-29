#include <notre.hpp>

#include <string_view>

#include "check.hpp"

static constexpr auto pattern =
    ctll::fixed_string("([a-z]++),([a-z]++),([a-z]++),([a-z]++),([a-z]++)");

constexpr size_t total_size(std::string_view text) {
  const auto result = notre::match<pattern>(text);
  if (!result)
    return 0;
  return std::string_view(result.get<1>()).size() +
         std::string_view(result.get<2>()).size() +
         std::string_view(result.get<3>()).size() +
         std::string_view(result.get<4>()).size() +
         std::string_view(result.get<5>()).size();
}

CHECK(total_size("a,bb,ccc,dd,e") == 9);
CHECK(total_size("a,bb,ccc,dd") == 0);
