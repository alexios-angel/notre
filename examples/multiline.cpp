// Texts with lines. In the functions that begin with multiline_, ^ and $ match
// at the begin and the end of each line, and . stops at the end of a line.
//
// Build: make multiline

#include <iostream>
#include <notre.hpp>
#include <string_view>

using namespace std::literals;

constexpr auto notes = "# Shopping\nmilk: 2\neggs: 12\n---\n# Garden\n"sv;

static_assert(notre::multiline_starts_with<"# .*">(notes) == "# Shopping"sv);
static_assert(notre::starts_with<"# .*">(notes) == notes);

static_assert(notre::multiline_match<"# .*">("# Garden"sv));
static_assert(!notre::multiline_match<"# .*">("# Garden\ntulips"sv));

int main() {
  // each line that says how many
  for (auto item : notre::multiline_search_all<"^([a-z]+): ([0-9]+)$">(notes)) {
    std::cout << item.get<2>() << " of " << item.get<1>() << "\n";
  }

  // the same with an iterator
  auto title = notre::multiline_iterator<"^# (.+)$">(notes);
  for (; title != notre::sentinel; ++title) {
    std::cout << "title: " << (*title).get<1>() << "\n";
  }

  // a line of dashes between two pages
  int pages = 0;
  for (auto page : notre::multiline_split<"^---$\n">(notes)) {
    std::cout << "page " << ++pages << " has " << page.size()
              << " characters\n";
  }

  // one line after the other, up to an empty one
  int lines = 0;
  for (auto line : notre::multiline_tokenize<"(.+)\n">(notes)) {
    std::cout << ++lines << " " << line.get<1>() << "\n";
  }
}
