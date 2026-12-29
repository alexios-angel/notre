#include <notre.hpp>

#include "check.hpp"

static constexpr auto pattern = ctll::fixed_string(L"[a-z]+");

constexpr bool finds(const wchar_t *begin, const wchar_t *end) {
  return bool(notre::re<pattern>().search(begin, end));
}

static constexpr wchar_t text[]{L"1abc"};

CHECK(finds(text, text + 4));
CHECK(!finds(text, text + 1));
