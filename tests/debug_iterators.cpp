// Subjects whose iterators end the program when they are used wrongly.
#define _GLIBCXX_DEBUG
#define _LIBCPP_HARDENING_MODE _LIBCPP_HARDENING_MODE_DEBUG
#include "check.hpp"
#include <deque>
#include <forward_list>
#include <list>
#include <notre.hpp>
#include <string>
#include <string_view>
#include <vector>
#if __has_include(<version>)
#include <version>
#endif

using namespace std::string_view_literals;

static constexpr ctll::fixed_string number = "([a-z])?[0-9]+";
static constexpr ctll::fixed_string repeated = "([a-z])(?:[a-z]|[0-9])*\\1";
static constexpr ctll::fixed_string line = "^[a-z]+$";
static constexpr ctll::fixed_string end = "$";
static constexpr ctll::fixed_string space = "\\s";

/// Finds everything in a text that a container has.
template <typename Text> struct found_in {
  Text text;

  explicit found_in(std::string_view all) : text(all.begin(), all.end()) {}

  template <typename Matches> static std::string list(const Matches &matches) {
    std::string all;
    for (const auto &match : matches) {
      all += "[" + match.to_string() + "]";
    }
    return all;
  }

  bool holds() const {
    const auto last = notre::search<number>(text);
    return list(notre::search_all<number>(text)) == "[12][c3]" &&
           list(notre::search_all<repeated>(text)) == "[abca]" &&
           list(notre::split<space>(text)) == "[ab][abca][12][c3]" &&
           list(notre::tokenize<space>(text)) == "" &&
           !notre::match<line>(text) && !notre::starts_with<number>(text) &&
           notre::search<end>(text).size() == 0 && !last.template get<1>() &&
           last.template get<1>().size() == 0 &&
           last.template get<1>().to_string().empty();
  }
};

static constexpr auto sample = "ab abca 12 c3"sv;

CHECK_RUNNING(found_in<std::vector<char>>(sample).holds());
CHECK_RUNNING(found_in<std::string>(sample).holds());
CHECK_RUNNING(found_in<std::deque<char>>(sample).holds());
CHECK_RUNNING(found_in<std::list<char>>(sample).holds());
CHECK_RUNNING(found_in<std::forward_list<char>>(sample).holds());

// Only an iterator that can go back sees whether a line begins at a place.
template <typename Text> bool has_lines() {
  const found_in<Text> lines("ab\nc\n\nd");
  return lines.list(notre::multiline_search_all<line>(lines.text)) ==
         "[ab][c][d]";
}

CHECK_RUNNING(has_lines<std::vector<char>>());
CHECK_RUNNING(has_lines<std::string>());
CHECK_RUNNING(has_lines<std::deque<char>>());
CHECK_RUNNING(has_lines<std::list<char>>());

// There is no character at the end of a text, but its place has an address.
// Before C++20, only pointers can say it.
#if defined(__cpp_lib_ranges)
template <typename Text> bool has_addresses() {
  const Text text(sample.begin(), sample.end());
  const auto last = notre::search<end>(text);
  const auto none = notre::match<number>(text);
  return last.data() == text.data() + text.size() && last.to_view().empty() &&
         none.data() == nullptr && none.to_view().empty() &&
         notre::search<number>(text).template get<1>().data() == nullptr;
}

CHECK_RUNNING(has_addresses<std::vector<char>>());
CHECK_RUNNING(has_addresses<std::string>());
CHECK_RUNNING(has_addresses<std::string_view>());
#endif
