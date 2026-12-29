// notre: \^ looks at the character before it in multiline mode
#include <forward_list>
#include <notre.hpp>

static constexpr ctll::fixed_string pattern = "^b";

bool has_line(const std::forward_list<char> &text) {
  return bool(notre::multiline_search<pattern>(text));
}
