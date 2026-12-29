#ifndef NOTRE__GROUP_READER__HPP
#define NOTRE__GROUP_READER__HPP

#include "builder.hpp"
#include "cursor.hpp"

// Reads groups and everything else that begins with a parenthesis, and the
// numbers and names by which a pattern speaks of its groups.

namespace notre::detail {

struct group_reader {
  cursor in;
  builder out;
  int began; ///< where the thing that is being read begins

protected:
  // References to groups

  constexpr void refer(part kind, int number, int name) {
    out.refer(kind, number, name, began);
  }

  /// Reads the number of a group. With a sign it counts from here: -1 is the
  /// group that began last. Gives none when there is no number.
  constexpr int read_group_number() {
    const char32_t sign = in.peek();
    if (sign != U'-' && sign != U'+') {
      return read_number(in);
    }
    if (!is_digit(in.peek(1))) {
      return none;
    }
    ++in.at;
    const int distance = read_number(in);
    const int here = out.count.groups;
    if (distance == 0 || distance >= no_group - here) {
      return no_group;
    }
    return sign == U'+' ? here + distance : here + 1 - distance;
  }

  /// Reads the number or the name of a group, up to the character behind it.
  constexpr void read_target(part kind, char32_t last) {
    const int number = read_group_number();
    if (number == none) {
      return refer(kind, none, read_name(in, out, last));
    }
    need_end(in, last);
    refer(kind, number, none);
  }

  /// \g{1} and \g1 are what a group has matched, \g<1> and \g'1' match again.
  constexpr void read_g() {
    if (in.take(U'<')) {
      return read_target(part::call, U'>');
    }
    if (in.take(U'\'')) {
      return read_target(part::call, U'\'');
    }
    if (in.take(U'{')) {
      skip_spaces(in);
      return read_target(part::again, U'}');
    }
    const int number = read_group_number();
    if (number == none) {
      return in.fail("\\g needs the number or the name of a group");
    }
    refer(part::again, number, none);
  }

  constexpr void read_k() {
    const char32_t first = in.peek();
    if (first != U'{' && first != U'<' && first != U'\'') {
      return in.fail("\\k needs the name of a group");
    }
    ++in.at;
    if (first == U'{') {
      skip_spaces(in);
    }
    const char32_t last = first == U'{' ? U'}' : first == U'<' ? U'>' : first;
    refer(part::again, none, read_name(in, out, last));
  }

  // What begins with a parenthesis

  constexpr void read_parenthesis() {
    if (in.peek() == U'*') {
      return in.fail("notre has no verbs such as (*FAIL)");
    }
    if (!in.take(U'?')) {
      return out.begin(part::group, out.count.groups + 1);
    }
    const char32_t kind = in.peek();
    ++in.at;
    switch (kind) {
    case U':':
      return out.begin(part::branch);
    case U'>':
      return out.begin(part::atomic);
    case U'=':
      return out.begin(part::look);
    case U'!':
      return out.begin(part::look, none, none, negative);
    case U'<':
      return read_angle();
    case U'\'':
      return begin_named(U'\'');
    case U'P':
      return read_python();
    case U'&':
      return refer(part::call, none, read_name(in, out, U')'));
    case U'(':
      return read_condition();
    case U'C':
      return read_callout();
    case U'#':
      return skip_comment();
    default:
      --in.at;
      return read_call_or_mode();
    }
  }

  constexpr void read_angle() {
    if (in.take(U'=')) {
      return out.begin(part::look, none, none, behind);
    }
    if (in.take(U'!')) {
      return out.begin(part::look, none, none, behind | negative);
    }
    begin_named(U'>');
  }

  constexpr void begin_named(char32_t last) {
    const int place = in.at;
    const int name = read_name(in, out, last);
    if (out.find_name(name).number != 0) {
      in.object("another group has this name", in.at - place);
    }
    out.begin(part::group, out.count.groups + 1, name);
  }

  /// (?P<name>...), (?P>name) and (?P=name) come from Python.
  constexpr void read_python() {
    if (in.take(U'<')) {
      return begin_named(U'>');
    }
    if (in.take(U'>')) {
      return refer(part::call, none, read_name(in, out, U')'));
    }
    in.need(U'=', "(?P needs <, > or = behind it");
    refer(part::again, none, read_name(in, out, U')'));
  }

  constexpr void skip_comment() {
    while (!in.ended() && in.peek() != U')') {
      ++in.at;
    }
    in.need(U')', "the ) of a comment is missing");
  }

  constexpr void read_call_or_mode() {
    const int number = read_group_number();
    if (number != none) {
      in.need(U')', "the number has to end here");
      return refer(part::call, number, none);
    }
    do {
      if (!out.switch_mode(in.peek())) {
        return in.fail("there is no such group or option");
      }
      ++in.at;
    } while (!in.take(U')'));
  }

  /// Reads the rest of (?C), (?C7) or (?C'name').
  constexpr void read_callout() {
    const char32_t quote = in.peek();
    const bool named = quote == U'\'' || quote == U'"';
    const int name = named ? out.count.units : none;
    const int number = named ? read_quoted(in, out) : read_number(in);
    in.need(U')', "the callout has to end here");
    out.add(part::callout, number == none ? 0 : number, name);
  }

  // Conditions

  constexpr void read_condition() {
    if (in.peek() == U'?') {
      out.begin(part::test);
      read_parenthesis();
      if (out.top().kind != part::look) {
        in.fail("only a group or a look can be a condition");
      }
      return;
    }
    const int number = read_group_number();
    if (number != none) {
      in.need(U')', "the number has to end here");
      return begin_test(number, none);
    }
    const char32_t quote = in.peek();
    if (quote == U'<' || quote == U'\'') {
      ++in.at;
      const int name = read_name(in, out, quote == U'<' ? U'>' : quote);
      in.need(U')', "the condition has to end here");
      return begin_test(none, name);
    }
    const int name = read_name(in, out, U')');
    if (is_same_name(out.units + name, U"DEFINE")) {
      return out.begin(part::define);
    }
    if (out.units[name] == U'R' && !is_letter(out.units[name + 1])) {
      return in.fail("notre can't ask whether this is a recursion", 1);
    }
    begin_test(none, name);
  }

  constexpr void begin_test(int number, int name) {
    out.begin(part::test, number, name);
    out.top().at = began;
  }
};

} // namespace notre::detail

#endif
