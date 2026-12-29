#include "check.hpp"
#include <notre/reader.hpp>

// How the text of a pattern is read, and where a mistake is.

template <size_t N> constexpr int mistake_in(const char32_t (&pattern)[N]) {
  return notre::detail::read<static_cast<int>(N) - 1>(pattern).problem;
}

CHECK(mistake_in(U"") == notre::detail::none);
CHECK(mistake_in(U"(a|b)*c") == notre::detail::none);

// the place of a mistake is where its character is, or the end of the text
CHECK(mistake_in(U"a)") == 1);
CHECK(mistake_in(U"a(b") == 3);
CHECK(mistake_in(U"a\\") == 2);
CHECK(mistake_in(U"a\\i") == 2);
CHECK(mistake_in(U"*a") == 0);
CHECK(mistake_in(U"a|+") == 2);
CHECK(mistake_in(U"a**") == 2);
CHECK(mistake_in(U"a{3,2}") == 5);
CHECK(mistake_in(U"(?<1a>x)") == 3);
CHECK(mistake_in(U"(?<a") == 4);
CHECK(mistake_in(U"(?y)") == 2);
CHECK(mistake_in(U"(?#x") == 4);
CHECK(mistake_in(U"(?=a\\K)") == 5);

// numbers of characters
CHECK(mistake_in(U"\\x") == 2);
CHECK(mistake_in(U"\\xg") == 2);
CHECK(mistake_in(U"\\x{}") == 3);
CHECK(mistake_in(U"\\x{41") == 5);
CHECK(mistake_in(U"\\u004") == 5);
CHECK(mistake_in(U"\\o{9}") == 3);

// sets
CHECK(mistake_in(U"[a") == 2);
CHECK(mistake_in(U"[]") == 1);
CHECK(mistake_in(U"[a-") == 3);
CHECK(mistake_in(U"[[:nope:]]") == 3);
CHECK(mistake_in(U"[[.a.]]") == 2);
CHECK(mistake_in(U"[a-\\d]") == 5);
CHECK(mistake_in(U"[\\w-a]") == 5);
CHECK(mistake_in(U"[\\p]") == 3);
CHECK(mistake_in(U"\\p{}") == 4);

// groups that don't exist, which are named before the end of the pattern
CHECK(mistake_in(U"a(?1)") == 1);
CHECK(mistake_in(U"a(?+1)(b)") == notre::detail::none);
CHECK(mistake_in(U"(a)\\2") == 3);
CHECK(mistake_in(U"(a)\\g{-2}") == 3);
CHECK(mistake_in(U"(?<a>x)\\k<b>") == 7);
CHECK(mistake_in(U"(?<a>x)(?&ab)") == 7);
CHECK(mistake_in(U"(?(1)a)") == 0);
CHECK(mistake_in(U"(?(1)(a))") == notre::detail::none);
CHECK(mistake_in(U"(a)(?(1)b|c|d)") == 11);
CHECK(mistake_in(U"(?(DEFINE)a|b)") == 11);
