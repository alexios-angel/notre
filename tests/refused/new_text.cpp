// notre: the new text of replace_all has a mistake
#include <notre.hpp>
#include <string>

static constexpr ctll::fixed_string pattern = "(a)";
static constexpr ctll::fixed_string text = "$1 costs $5";

std::string replace(std::string_view subject) {
  return notre::replace_all<pattern, text>(subject);
}
