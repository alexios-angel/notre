// verbose_regex_error<8,.* 2,.* 6>|position 8 [(]line 2, column 6[)]
#define NOTRE_VERBOSE_ERRORS
#include <notre.hpp>

static constexpr ctll::fixed_string pattern = "ab\nc(d|e";

bool has_match(std::string_view text) {
  return bool(notre::search<pattern>(text));
}
