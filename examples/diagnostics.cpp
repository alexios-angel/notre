// What is wrong with a pattern, and how notre has read it.
//
// A pattern with a mistake is an error while compiling, which shows the place.
// A program can also ask, and a test can make sure.
//
// Build: make diagnostics

#include <iostream>
#include <notre.hpp>

static_assert(notre::valid<"a(b|c)">);
static_assert(!notre::valid<"a(b|c">);

constexpr notre::error_info_t mistake = notre::error_info<"a(b|c">();
static_assert(mistake.kind == notre::error_kind::syntax);
static_assert(mistake.position == 5);
static_assert(mistake.line == 1 && mistake.column == 6);

int main() {
  std::cout << notre::error_message<"a(b|c">() << "\n\n";
  std::cout << notre::debug::dump_ast<"a(b|c)+\\d">();
}
