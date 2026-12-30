// Measures how fast notre is with a compiler and its options:
//
//   c++ -std=c++20 -O3 -I include tools/speed.cpp -o speed && ./speed
//   cl /std:c++20 /O2 /EHsc /I include tools\speed.cpp && speed
//
// The figures of one computer can only be compared with each other, and those
// for short texts change by a few tenths from one build to the next.

#include <notre.hpp>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>

namespace {

/// 16 MB of words, always the same ones.
std::string make_text() {
  constexpr std::string_view words[]{
      "Tom",         "went",       "down",
      "to",          "the",        "river",
      "Huckleberry", "said",       "(what)",
      "a",           "raft",       "\"yes\"",
      "and",         "1884-12-10", "it",
      "was",         "raining",    "again",
      "all",         "day",        "tom@example.org"};
  std::string text;
  unsigned chance = 1;
  while (text.size() < 16'000'000) {
    chance = (chance * 1'664'525) + 1'013'904'223;
    text += words[(chance >> 16U) % std::size(words)];
    text += chance >> 28U == 0 ? ".\n" : " ";
  }
  return text;
}

/// Calls the function a few times and gives the least time in nanoseconds.
template <typename F> double measure(F function) {
  double least = 1e18;
  for (int round = 0; round < 5; ++round) {
    const auto begin = std::chrono::steady_clock::now();
    function();
    const auto end = std::chrono::steady_clock::now();
    least = std::min(
        least, std::chrono::duration<double, std::nano>(end - begin).count());
  }
  return least;
}

/// How long it takes to find all matches in the text.
template <typename Search>
void search(Search search_all, const char *name, std::string_view text) {
  std::size_t count = 0;
  const double time = measure([&] {
    count = 0;
    for ([[maybe_unused]] const auto &match : search_all(text)) {
      ++count;
    }
  });
  std::printf("%8.3f GB/s  search %-38s %8zu matches\n",
              static_cast<double>(text.size()) / time, name, count);
}

/// How long it takes to match one short text.
template <typename Match>
void match(Match match_whole, const char *name, const char *text) {
  constexpr int times = 1'000'000;
  std::size_t count = 0;
  // The compiler must not know that the text is the same each time.
  const char *volatile hidden = text;
  const double time = measure([&] {
    count = 0;
    for (int i = 0; i < times; ++i) {
      count += match_whole(std::string_view(hidden)) ? 1U : 0U;
    }
  });
  std::printf("%8.2f ns    match  %-38s %s\n", time / times, name,
              count == 0 ? "differs" : "matches");
}

} // namespace

#define SEARCH(pattern) search(notre::search_all<pattern>, #pattern, text)
#define MATCH(pattern, subject) match(notre::match<pattern>, #pattern, subject)

int main() {
  const std::string text = make_text();
  SEARCH("Huckleberry");
  SEARCH("Tom|Huck|Becky");
  SEARCH("[a-z]+ing");
  SEARCH("[0-9]{4}-[0-9]{2}-[0-9]{2}");
  SEARCH("[a-z.]+@[a-z]+[.][a-z]{2,}");
  SEARCH("[(][^)]*[)]");
  SEARCH("Tom.{1,20}river");
  SEARCH("(?:[^a-z]|^)again");
  SEARCH("([(](?:[^()]++|(?1))*[)])");
  MATCH("([0-9]{4})-([0-9]{2})-([0-9]{2})", "1884-12-10");
  MATCH("[a-z.]+@[a-z]+[.][a-z]{2,}", "tom@example.org");
  MATCH("(?:GET|POST|PUT) ([^ ]+) HTTP/1[.][01]", "PUT /index.html HTTP/1.1");
  MATCH("[+-]?[0-9]+(?:[.][0-9]*)?(?:[eE][+-]?[0-9]+)?", "-12.75e10");
  MATCH("#(?:[0-9a-fA-F]{3}){1,2}", "#ff88zz");
}
