// problem_at_position<8>
#include <notre.hpp>

static constexpr ctll::fixed_string pattern = "ab\nc(d|e";

bool has_match(std::string_view text) {
  return bool(notre::search<pattern>(text));
}
