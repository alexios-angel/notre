#include <notre.hpp>

#include <string_view>

#include "check.hpp"

// The same long word twice, and a shorter one that is the beginning of both.
static constexpr inline auto pattern =
    ctll::fixed_string{"abcdefghijklmnopqrstuvwxy|abcdefghijklmnopqrstuvwxyz|"
                       "abcdefghijklmnopqrstuvwxyz"};
static constexpr inline auto matcher = notre::re<pattern>();

CHECK(matcher.match("abcdefghijklmnopqrstuvwxy"));
CHECK(matcher.match("abcdefghijklmnopqrstuvwxyz"));
CHECK(!matcher.match("abcdefghijklmnopqrstuvwx"));
