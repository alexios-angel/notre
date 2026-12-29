#include "check.hpp"
#include <cstddef>
#include <notre/plan.hpp>
#include <notre/reader.hpp>

// How patterns are matched when they run. A plan with more ways than a pattern
// needs still leads to the right answers, only slowly, so no other test would
// notice.

using namespace notre::detail;

/// How a whole pattern is matched, in a search or up to the end.
template <std::size_t N>
constexpr way way_of(const char32_t (&what)[N], bool to_end = false) {
  const auto code = read<static_cast<int>(N) - 1>(what);
  const program all = code.view();
  part_plan plans[4 * N + 8]{};
  planner{all, plans, 0, to_end}.make();
  return plans[all.count.nodes - 1].how;
}

// The next character decides.
CHECK(way_of(U"[a-z]+[0-9]") == way::only);
CHECK(way_of(U"[a-z]+[a-c]") == way::first);
CHECK(way_of(U"\"(?:[^\"\\\\]|\\\\.)*\"") == way::only);
CHECK(way_of(U"(?:cat|dog|)s") == way::only);
CHECK(way_of(U"(?:cat|dog|)d") == way::first);
CHECK(way_of(U"(\\w+)\\s+(\\w+)=") == way::only);

// Another loop would only take again what the first one gives back.
CHECK(way_of(U"[0-9]+\\.?[0-9]*(?:e[0-9]+)?", true) == way::only);
CHECK(way_of(U"[0-9]+\\.?[0-9]*[0-9e]", true) == way::first);

// A few characters decide.
CHECK(way_of(U"(?:25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]\\d|\\d)\\.") == way::only);
CHECK(way_of(U"(?:POST|PUT|PATCH) ") == way::only);
CHECK(way_of(U"(?:/[^/\\s]+)+/?", true) == way::only);
CHECK(way_of(U"(?:\\s+\\w+=)*\\s*>") == way::only);
CHECK(way_of(U"(?:ab|abc)c") == way::first);
CHECK(way_of(U"(?:ab)*abc") == way::first);
CHECK(way_of(U"(?:ab|cd|ac)b") == way::only);

// Nothing can fail behind the part.
CHECK(way_of(U"\\w+") == way::only);
CHECK(way_of(U"x(?:ab|abc|a?)") == way::only);
CHECK(way_of(U"x(?:ab|abc|a?)a", true) == way::first);
CHECK(way_of(U"(?>a+b*)a", true) == way::only);
CHECK(way_of(U"\\w++\\w", true) == way::only);

// All ways through the part end at the same place.
CHECK(way_of(U"((?:ab|a)b?)c", true) == way::only);
CHECK(way_of(U"((?:ab|a)b?)b", true) == way::first);
CHECK(way_of(U"((?:ab|a)b?)c\\1", true) == way::first);

// The machine has to do it.
CHECK(way_of(U"(?:ab|a)*b") == way::unknown);
CHECK(way_of(U"(?:a?b?)*") == way::unknown);
CHECK(way_of(U"(a)(?(1)b|c)") == way::unknown);
CHECK(way_of(U"a\\Kb") == way::unknown);
CHECK(way_of(U"(\\1a|b)+") == way::unknown);
CHECK(way_of(U"(a(?1)?b)") == way::unknown);
