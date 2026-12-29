// notre_this_match_takes_too_many_steps
#include <notre.hpp>

static constexpr ctll::fixed_string pattern = "(a|a)*\\1b";

static_assert(
    !notre::match<pattern>("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
