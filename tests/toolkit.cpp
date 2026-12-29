#include "check.hpp"
#include <ctll.hpp>

// ctll is a toolkit for grammars, and this is a small language made with it:
// sums of digits, such as (1+2)+3. notre reads patterns without this parser, so
// no other test would notice when it breaks.

/// The rules say what comes next on the stack for a symbol there and the next
/// character of the text.
struct sums {
  struct add : ctll::action {};
  struct shout : ctll::action {};
  struct sum {};
  struct rest {};
  using _start = sum;

  static constexpr auto rule(sum, ctll::range<'0', '9'>)
      -> ctll::push<ctll::anything, add, rest>;
  static constexpr auto rule(sum, ctll::term<'('>)
      -> ctll::push<ctll::anything, sum, ctll::term<')'>, rest>;
  static constexpr auto rule(rest, ctll::set<'+', '-'>)
      -> ctll::push<ctll::anything, sum>;
  static constexpr auto rule(rest, ctll::term<'!'>)
      -> ctll::push<ctll::term<'!'>, shout>;
  static constexpr auto rule(rest, ctll::term<')'>) -> ctll::epsilon;
  static constexpr auto rule(rest, ctll::epsilon) -> ctll::epsilon;
};

/// What the parser carries through the text.
template <int Value> struct total {
  static constexpr int value = Value;
};

struct adding {
  /// Adds the digit that was read last.
  template <auto Digit, int Before>
  static constexpr auto apply(sums::add, ctll::term<Digit>, total<Before>)
      -> total<Before + (Digit - '0')> {
    return {};
  }
  /// More than 9 is too much to shout.
  template <auto V, int Before>
  static constexpr auto apply(sums::shout, ctll::term<V>, total<Before>)
      -> ctll::conditional<(Before > 9), ctll::reject, total<Before * 2>> {
    return {};
  }
};

/// The sum of a text. When it isn't right, -1 and one less for each character
/// before the mistake.
template <typename Result> constexpr int sum_in(Result result) {
  return result ? Result::output_type::value
                : -1 - static_cast<int>(result.position);
}
template <typename Parser> constexpr int sum_of() {
  return sum_in(Parser::template trampoline_decide<total<0>>());
}

#define ADDS_UP(text, sum)                                                     \
  static constexpr auto PATTERN_NAME(__LINE__) = ctll::fixed_string(text);     \
  CHECK(sum_of<ctll::parser<sums, PATTERN_NAME(__LINE__), adding>>() == (sum))

ADDS_UP("7", 7);
ADDS_UP("1+2+3", 6);
ADDS_UP("(1+(2+3))+(4)", 10);
ADDS_UP("(1+2)+3!", 12);

ADDS_UP("", -1);
ADDS_UP("1+", -3);
ADDS_UP("1+(2", -5);
ADDS_UP("1+2)", -4);
ADDS_UP("12", -2);
ADDS_UP("5+5!", -5); // an action can refuse a text too

// Without actions, only the rules decide.
static constexpr auto loud = ctll::fixed_string("5+5!");
CHECK(ctll::parser<sums, loud>::correct_with<>);
CHECK(!ctll::parser<sums, loud, adding>::correct_with<total<0>>);

/// Knows only one of the two actions.
struct counting {
  template <auto Digit, int Before>
  static constexpr auto apply(sums::add, ctll::term<Digit>, total<Before>)
      -> total<Before + 1> {
    return {};
  }
};
CHECK(sum_of<ctll::parser<sums, loud, counting, true>>() == 2);

// Lists of types

template <char> struct item {};
using a = item<'a'>;
using b = item<'b'>;
using c = item<'c'>;

template <typename T> constexpr bool same(T, T) { return true; }
template <typename T, typename Other> constexpr bool same(T, Other) {
  return false;
}

CHECK(ctll::empty(ctll::list<>()));
CHECK(!ctll::empty(ctll::list<a>()));
CHECK(ctll::size(ctll::list<a, b, a>()) == 3);

CHECK(same(ctll::concat(ctll::list<a>(), ctll::list<b, c>()),
           ctll::list<a, b, c>()));
CHECK(same(ctll::push_front(a(), ctll::list<b>()), ctll::list<a, b>()));
CHECK(same(ctll::push_front(ctll::list<a, b>(), ctll::list<c>()),
           ctll::list<a, b, c>()));
CHECK(same(ctll::push_front(ctll::epsilon(), ctll::list<b>()),
           ctll::list<b>()));
CHECK(same(ctll::push_front(ctll::pop_input(), ctll::list<b>()),
           ctll::list<b>()));
CHECK(same(ctll::pop_front(ctll::list<a, b>()), ctll::list<b>()));
CHECK(same(ctll::pop_front_and_push_front(c(), ctll::list<a, b>()),
           ctll::list<c, b>()));

CHECK(same(ctll::front(ctll::list<a, b>()), a()));
CHECK(same(ctll::front(ctll::list<>(), c()), c()));
CHECK(same(ctll::pop_and_get_front(ctll::list<a, b>()).front, a()));
CHECK(same(ctll::pop_and_get_front(ctll::list<a, b>()).list, ctll::list<b>()));
CHECK(same(ctll::pop_and_get_front(ctll::list<>(), c()).front, c()));

CHECK(same(ctll::rotate(ctll::list<a, b, c>()), ctll::list<c, b, a>()));
CHECK(ctll::exists_in(b(), ctll::list<a, b>()));
CHECK(!ctll::exists_in(c(), ctll::list<a, b>()));
CHECK(same(ctll::add_item(c(), ctll::list<a, b>()), ctll::list<a, b, c>()));
CHECK(same(ctll::add_item(a(), ctll::list<a, b>()), ctll::list<a, b>()));
CHECK(same(ctll::remove_item(b(), ctll::list<a, b, c, b>()),
           ctll::list<a, c>()));
