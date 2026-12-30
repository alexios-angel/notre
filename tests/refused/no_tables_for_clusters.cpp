// notre: this pattern needs the tables of Unicode
#include <notre.hpp>

static constexpr ctll::fixed_string pattern = "\\X";

bool has_cluster(std::string_view text) {
  return bool(notre::search<pattern>(text));
}
