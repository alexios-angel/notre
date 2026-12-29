// notre: the pattern has no group with this number or name
#include <notre.hpp>

static constexpr ctll::fixed_string pattern = "(a)";

auto second_group(std::string_view text) {
  return notre::search<pattern>(text).get<2>();
}
