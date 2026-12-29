#include "check.hpp"
#include <ctll/fixed_string.hpp>

constexpr auto a = ctll::fixed_string{"\0\0"};

CHECK(a.correct());
CHECK(a.size() == 2u);

constexpr auto b = ctll::fixed_string{"\0"};

CHECK(b.correct());
CHECK(b.size() == 1u);

constexpr auto c = ctll::fixed_string{""};

CHECK(c.correct());
CHECK(c.size() == 0u);
