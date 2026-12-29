#include <notre.hpp>

#include "check.hpp"

static constexpr auto pattern = ctll::fixed_string(".?|(..+?)\\g{1}+");

constexpr bool is_prime(std::string_view input) {
  return !notre::match<pattern>(input);
}

CHECK(!is_prime(""));
CHECK(!is_prime("a"));
CHECK(is_prime("aa"));
CHECK(is_prime("aaa"));
CHECK(!is_prime("aaaa"));
CHECK(is_prime("aaaaa"));
CHECK(!is_prime("aaaaaa"));
CHECK(is_prime("aaaaaaa"));
CHECK(!is_prime("aaaaaaaa"));
CHECK(!is_prime("aaaaaaaaa"));
CHECK(!is_prime("aaaaaaaaaa"));
CHECK(is_prime("aaaaaaaaaaa"));
