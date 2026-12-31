#include <notre.hpp>

#include "check.hpp"

// How many characters parts of a pattern can match, above all when the numbers
// get larger than an int.

using namespace notre::detail;

constexpr bool is(length all, int least, int most) {
  return all.least == least && all.most == most;
}

CHECK(is(length{1, 2} + length{3, 4}, 4, 6));
CHECK(is(length{1, 2} + any_length, 1, none));
CHECK(is(length{longest - 1, longest - 1} + length{1, 1}, longest, longest));
CHECK(is(length{longest, longest} + length{1, 1}, longest, none));

CHECK(is(length{1, 2} | length{3, 4}, 1, 4));
CHECK(is(any_length | length{3, 4}, 0, none));

CHECK(is(repeated({2, 3}, 4, 5), 8, 15));
CHECK(is(repeated({2, 3}, 4, none), 8, none));
CHECK(is(repeated({2, none}, 4, 5), 8, none));
CHECK(is(repeated({0, 0}, 5, none), 0, 0));
CHECK(is(repeated({2, 3}, 0, 0), 0, 0));
CHECK(is(repeated({70'000, 70'000}, 70'000, 70'000), longest, none));
