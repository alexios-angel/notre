// Subroutine calls: re-execute a group's PATTERN (unlike a backreference,
// which re-matches the group's captured text).
//
//   (?1) (?2) ...    call group by number ((?-1)/(?+1) relative)
//   (?&name)         call group by name (also (?P>name), \g<name>, \g'name')
//   (?(DEFINE)...)   a group container that never matches by itself;
//                    its groups exist to be called
//
// A call may be inside of its own group, so patterns can match brackets
// in brackets. DEFINE makes libraries of patterns.
//
// Build: make subroutines

#include <iostream>
#include <notre.hpp>
#include <string_view>

using namespace std::literals;

// call by number: the same pattern matched twice, not the same text
static_assert(notre::match<"([ab]c)(?1)">("acbc"sv)); // "ac" then "bc"
static_assert(!notre::match<"([ab]c)\\g{1}">(
    "acbc"sv)); // backreference: text must repeat

// captures set inside a call revert when it returns (calls do not capture)
static_assert(notre::match<"([ab]c)(?1)">("acbc"sv).get<1>() == "ac"sv);

// a call can go another way when what follows needs it, as in PCRE2
static_assert(notre::match<"(a|ab)z(?1)c">("azac"sv));
static_assert(notre::match<"(a|ab)z(?1)c">("azabc"sv));

// a group that calls itself: brackets in brackets
constexpr auto is_balanced = notre::match<"(\\((?:[^()]|(?1))*\\))">;
static_assert(is_balanced("(a(b)(c(d)))"sv));
static_assert(!is_balanced("(a(b)"sv));

// a DEFINE library: named building blocks, used by calling them
constexpr auto is_date =
    notre::match<"(?(DEFINE)"
                 "(?<d2>[0-9][0-9])"
                 "(?<d4>(?&d2)(?&d2))" // definitions can call each other
                 ")"
                 "(?&d4)-(?&d2)-(?&d2)">;

static_assert(is_date("2026-07-10"sv));
static_assert(!is_date("26-07-10"sv));

int main() {
  std::cout << std::boolalpha;
  std::cout << "([ab]c)(?1) on 'acbc':      "
            << bool(notre::match<"([ab]c)(?1)">("acbc"sv)) << "\n";
  std::cout << "([ab]c)\\g{1} on 'acbc':     "
            << bool(notre::match<"([ab]c)\\g{1}">("acbc"sv))
            << " (backreference needs repeated text)\n";
  std::cout << "is_date('2026-07-10'):      " << bool(is_date("2026-07-10"sv))
            << "\n";
  std::cout << "is_date('2026-7-10'):       " << bool(is_date("2026-7-10"sv))
            << "\n";

  // named call, all four syntaxes
  std::cout << "(?<w>ab)(?&w) on 'abab':    "
            << bool(notre::match<"(?<w>ab)(?&w)">("abab"sv)) << "\n";
  std::cout << "(?<w>ab)\\g<w> on 'abab':    "
            << bool(notre::match<"(?<w>ab)\\g<w>">("abab"sv)) << "\n";
}
