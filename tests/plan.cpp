#include "check.hpp"
#include <cstddef>
#include <notre/matching.hpp>
#include <notre/plan.hpp>
#include <notre/reader.hpp>
#include <notre/searching.hpp>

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

// What a loop could give back, the loop around it would only take again.
CHECK(way_of(U"\"(?:[^\"\\\\]+|\\\\.)*\"") == way::only);
CHECK(way_of(U"(a+)+b") == way::only);
CHECK(way_of(U"(?:\\w+\\s?)+", true) == way::only);
CHECK(way_of(U"(?:(?:a+b?)*c)+d") == way::only);
CHECK(way_of(U"(?:(?:ab)+|c)*d") == way::only);
CHECK(way_of(U"(?:a+(?=a)|b)+c") == way::only);
CHECK(way_of(U"(?:a+(?=a)|b)+", true) == way::only);
CHECK(way_of(U"(?:a+|b)+a") == way::unknown);
CHECK(way_of(U"(?:a+|b){2,}c") == way::unknown);
CHECK(way_of(U"(?:a+|b){2,}+c") == way::unknown);
CHECK(way_of(U"(?:a+|b)++c") == way::only);
CHECK(way_of(U"(?:a+|b){1,5}c") == way::unknown);
CHECK(way_of(U"(?:a{2,3}|b)+c") == way::unknown);
CHECK(way_of(U"(?:a+?|b)+c") == way::unknown);
CHECK(way_of(U"(?:a+|[ab])+c") == way::unknown);
CHECK(way_of(U"(?:ax|a+)+;") == way::unknown);
CHECK(way_of(U"(?:ba+|ac)+;") == way::unknown);
CHECK(way_of(U"(?:\\Xxa+)+;") == way::unknown);
CHECK(way_of(U"(?:(?:bx|cx|dx|ex|fx|gx|hx|ix|jx|kx|lx|mx|ax)a+)+;") ==
      way::unknown);
CHECK(way_of(U"(?:(?:a+b?)*c?){3}d") == way::unknown);
CHECK(way_of(U"(?:(a+)|b)+c\\1") == way::unknown);

// Behind such a loop another round begins, or nothing can fail.
CHECK(way_of(U"(?:[A-Z][a-z]+ ?){2,}") == way::only);
CHECK(way_of(U"(?:[A-Z][a-z]+ ?){2,5}", true) == way::only);
CHECK(way_of(U"(?:[A-Z][a-z]+ ?){2,}x") == way::unknown);
CHECK(way_of(U"(?:[A-Z][a-z]+\\b){2,}") == way::unknown);
CHECK(way_of(U"(?>(?:[A-Z][a-z]+ ?){2,})x") == way::only);
CHECK(way_of(U"(?>(?:[A-Z][a-z]+\\b){2,})x") == way::unknown);

// A few characters decide.
CHECK(way_of(U"(?:25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]\\d|\\d)\\.") == way::only);
CHECK(way_of(U"(?:POST|PUT|PATCH) ") == way::only);
CHECK(way_of(U"(?:/[^/\\s]+)+/?", true) == way::only);
CHECK(way_of(U"(?:\\s+\\w+=)*\\s*>") == way::only);
CHECK(way_of(U"(?:ab|abc)c") == way::first);
CHECK(way_of(U"(?:ab)*abc") == way::first);
CHECK(way_of(U"(?:ab|cd|ac)b") == way::only);

// Both ways can begin with the same thing, be it a byte that isn't ASCII, some
// other character, or the end of the text.
CHECK(way_of(U"(?:\\x85|\\x85c)c") == way::first);
CHECK(way_of(U"(?:\\xE9|\\xE9c)c") == way::first);
CHECK(way_of(U"(?:\\x{101}|\\x{101}c)c") == way::first);
CHECK(way_of(U"(?:$|($))\\1") == way::first);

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

// Where a match can begin

/// A pattern with the plan for a search.
template <int Size> struct planned {
  reading<Size> code;
  part_plan plans[most_parts<Size>];

  constexpr int whole() const { return code.count.nodes - 1; }
  constexpr int first() const { return code.nodes[whole()].first; }
  constexpr route path() const { return {code.nodes, plans}; }
};

template <std::size_t N>
constexpr auto plan_for(const char32_t (&what)[N], unsigned char mode = 0) {
  constexpr int size = static_cast<int>(N) - 1;
  planned<size> all{read<size>(what), {}};
  const program code = all.code.view();
  planner{code, all.plans, mode, false}.make();
  return all;
}

/// Whether there is only one place to try.
template <std::size_t N>
constexpr bool has_one_start(const char32_t (&what)[N],
                             unsigned char mode = 0) {
  const auto all = plan_for(what, mode);
  const program code = all.code.view();
  return start_finder{code, all.plans, mode}.is_at_begin(all.first());
}

CHECK(has_one_start(U"^abc"));
CHECK(has_one_start(U"(?>\\Aabc|(\\Gd)ef)"));
CHECK(!has_one_start(U"^abc|def"));
CHECK(!has_one_start(U"(?m)^abc"));
CHECK(!has_one_start(U"^abc", lines));
CHECK(!has_one_start(U"abc$"));

/// Whether a match begins with all characters of one kind that are there. When
/// it fails behind them, it is no use to begin at a later one.
template <std::size_t N>
constexpr bool begins_with_run(const char32_t (&what)[N]) {
  const auto all = plan_for(what);
  const program code = all.code.view();
  return start_finder{code, all.plans, 0}.leading_run() != none;
}

CHECK(begins_with_run(U"[a-z]+ing"));
CHECK(begins_with_run(U"(?i)(a*)b"));
CHECK(!begins_with_run(U"[a-z]{2,8}x"));
CHECK(!begins_with_run(U"(?:ab)+c"));
CHECK(!begins_with_run(U"(\\w+)=\\1"));
CHECK(!begins_with_run(U"a"));
CHECK(!begins_with_run(U""));
CHECK(begins_with_run(U"x?(?:,;)*(\\s+)$"));
CHECK(!begins_with_run(U"(?: x)?\\s+$"));
CHECK(!begins_with_run(U"x\\s+$"));
CHECK(!begins_with_run(U"(?<=\\s)\\s+$"));
CHECK(!begins_with_run(U"(?:(?<=\\s))+\\s+$"));
CHECK(!begins_with_run(U"x?"));
CHECK(begins_with_run(U"^\\s+|\\s+$"));
CHECK(!begins_with_run(U"(?:[0-9]+a|x|\\Gy|\\d*b)c"));
CHECK(begins_with_run(U"(?:[0-9]+a|\\Gy|\\d*b)c"));
CHECK(!begins_with_run(U"(?m)^\\s+|\\s+$"));
CHECK(!begins_with_run(U"\\d+a|\\w+b"));
CHECK(!begins_with_run(U"[\\x00-\\xFF]+a|[\\s\\S]+b"));
CHECK(!begins_with_run(U"[\\x{100}b]+a|[\\x{101}b]+c"));

/// Whether a pattern has a part of this kind.
template <std::size_t N>
constexpr bool has_part_in(const char32_t (&what)[N], part kind) {
  return read<static_cast<int>(N) - 1>(what).count.has(kind);
}

CHECK(has_part_in(U"(a\\b)", part::word_edge));
CHECK(!has_part_in(U"(a$)", part::word_edge));

/// Whether a ^ matches in the middle of a subject.
template <std::size_t N>
constexpr bool has_lines(const char32_t (&what)[N], unsigned char mode = 0) {
  return has_line_begin(read<static_cast<int>(N) - 1>(what).view(), mode);
}

CHECK(has_lines(U"a(?m)^b"));
CHECK(has_lines(U"^b", lines));
CHECK(!has_lines(U"^b"));
CHECK(!has_lines(U"(?-m)^b", lines));
CHECK(!has_lines(U"b$", lines));

// The way through a pattern

/// How many parts from the first one on have only one way through them.
template <std::size_t N> constexpr int steps_of(const char32_t (&what)[N]) {
  const auto all = plan_for(what);
  return all.path().count_steps(all.first());
}

CHECK(steps_of(U"a[bc]d") == 3);
CHECK(steps_of(U"a(?:b|bc)cd") == 1);
CHECK(steps_of(U"(?:b|bc)cd") == 0);

/// Whether these steps go through the whole pattern.
template <std::size_t N>
constexpr bool has_only_steps(const char32_t (&what)[N]) {
  const auto all = plan_for(what);
  return all.path().behind_steps(all.first()) == marked(all.whole());
}

CHECK(has_only_steps(U"a[bc]+d"));
CHECK(!has_only_steps(U"a(?:b|bc)cd"));

/// How many characters to look for before a step, so that the next ones don't
/// have to.
template <std::size_t N>
constexpr int room_before(const char32_t (&what)[N], int step = 0) {
  const auto all = plan_for(what);
  return all.path().room_for(all.first(), step, false);
}

CHECK(room_before(U"ab[cd]e*f") == 3);
CHECK(room_before(U"ab[cd]e+f") == 4);
CHECK(room_before(U"ab[cd]e*f", 1) == 0); // the first step has looked
CHECK(room_before(U"ab[cd]e*f", 3) == 1);
CHECK(room_before(U"(?:ab)+c") == 0);
CHECK(room_before(U"a(?:b|bc)cd") == 1);

/// Whether the first branch in a loop can take many characters at once.
template <std::size_t N> constexpr bool takes_many(const char32_t (&what)[N]) {
  const auto all = plan_for(what);
  const node *nodes = all.code.nodes;
  return all.path().takes_many(nodes[nodes[all.first()].first].first);
}

CHECK(takes_many(U"(?:[a-z]|\\d\\d)*"));
CHECK(!takes_many(U"(?:\\d\\d|[a-z])*"));
CHECK(!takes_many(U"(?:[a-z]|\\d\\d){2,}"));

/// Whether a pattern has a group that could have to be changed back.
template <std::size_t N> constexpr bool has_groups(const char32_t (&what)[N]) {
  const auto all = plan_for(what);
  return all.path().has_groups(all.whole());
}

CHECK(has_groups(U"(?:a|(b))c"));
CHECK(!has_groups(U"(?:a|b)c"));

// The characters of a class

constexpr int size_of(char_class which) {
  int count = 0;
  for (std::uint64_t word : characters_of(which).bytes.words) {
    for (; word != 0; word &= word - 1) {
      ++count;
    }
  }
  return count;
}

CHECK(size_of(char_class::digit) == 10);
CHECK(size_of(char_class::word) == 63);
CHECK(size_of(char_class::space) == 6);
CHECK(size_of(char_class::horizontal) == 3); // without the wider spaces
CHECK(size_of(char_class::vertical) == 5);
CHECK(size_of(char_class::alnum) == 62);
CHECK(size_of(char_class::alpha) == 52);
CHECK(size_of(char_class::ascii) == 128);
CHECK(size_of(char_class::blank) == 2);
CHECK(size_of(char_class::cntrl) == 33);
CHECK(size_of(char_class::graph) == 94);
CHECK(size_of(char_class::lower) == 26);
CHECK(size_of(char_class::print) == 95);
CHECK(size_of(char_class::punct) == 32);
CHECK(size_of(char_class::upper) == 26);
CHECK(size_of(char_class::xdigit) == 22);
