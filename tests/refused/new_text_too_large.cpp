// notre: the new text of replace_all has a character that is too large
#include <notre.hpp>
#include <string>

static constexpr ctll::fixed_string pattern = "EUR";
static constexpr ctll::fixed_string text = u"\u20AC";

std::string replace(std::string_view subject) {
  return notre::replace_all<pattern, text>(subject);
}
