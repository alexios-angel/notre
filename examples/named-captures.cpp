// Named capture groups and numeric conversion.
//
// Groups declared as (?<name>...) — or with the equivalent (?P<name>...)
// and (?'name'...) syntaxes — can be accessed with get<"name">() (C++20).
// Numbered access get<N>() always works too: capture 0 is the whole
// match, explicit groups count from 1.
//
// to_number<R>() makes a number of a group, while compiling, too.
//
// Build: make named-captures

#include <iostream>
#include <notre.hpp>
#include <string>
#include <string_view>

using namespace std::literals;

// A member of a class needs the name of a type. This is that of group 2, in a
// text that has such iterators.
struct address {
  notre::captured_content<2>::storage<std::string_view::iterator> port;
};

constexpr address find_port(std::string_view text) {
  return {notre::match<"([^:]+)(?::([0-9]+))?">(text).get<2>()};
}

static_assert(find_port("localhost:8080"sv).port.to_number() == 8080);

// Without the group there is no text and no number, not even an empty one.
static_assert(find_port("localhost:80"sv).port.to_optional_view() == "80"sv);
static_assert(!find_port("localhost"sv).port.to_optional_view());
static_assert(!find_port("localhost"sv).port.to_optional_number());

int main() {
  constexpr auto url = "https://compile-time.re:443/index.html"sv;

  if (auto m = notre::match<"(?<scheme>[a-z]+)://(?<host>[^:/"
                            "]+)(?::(?<port>[0-9]+))?(?<path>/.*)?">(url)) {
    std::cout << "scheme: " << m.get<"scheme">() << "\n";
    std::cout << "host:   " << m.get<"host">() << "\n";

    // an optional group knows whether it participated in the match:
    if (auto port = m.get<"port">()) {
      std::cout << "port:   " << port.to_number<int>() << "\n";
    }

    std::cout << "path:   " << m.get<"path">() << "\n";

    // a copy that outlives the text, or something else instead
    std::string page = m.get<"path">().to_optional_string().value_or("/");
    std::cout << "page:   " << page << "\n";

    // the same groups are also reachable by number:
    std::cout << "get<1>: " << m.get<1>() << "\n";
  }

  // all three declaration syntaxes are equivalent, and \g{name}
  // backreferences work with any of them
  std::cout << std::boolalpha;
  std::cout << "(?P<w>ab) matches:      "
            << bool(notre::match<"(?P<w>ab)">("ab"sv)) << "\n";
  std::cout << "(?'w'ab)\\g{w} on abab:  "
            << bool(notre::match<"(?'w'ab)\\g{w}">("abab"sv)) << "\n";
}
