#ifndef NOTRE_GROUP_READER_HPP
#define NOTRE_GROUP_READER_HPP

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
    const int here = out.newest;
    if (distance == 0 ||
        distance > (sign == U'+' ? no_group - 1 - here : here)) {
      return no_group;
    }
    return sign == U'+' ? here + distance : here + 1 - distance;
  }

  /// Reads the number or the name of a group, up to the character behind it.
  constexpr void read_target(part kind, char32_t last) {
    const int number = read_group_number();
    if (number == none) {
      refer(kind, none, read_name(in, out, last));
      return;
    }
    need_end(in, last);
    refer(kind, number, none);
  }

  /// \g{1} and \g1 are what a group has matched, \g<1> and \g'1' match again.
  constexpr void read_g() {
    if (in.take(U'<')) {
      read_target(part::call, U'>');
      return;
    }
    if (in.take(U'\'')) {
      read_target(part::call, U'\'');
      return;
    }
    if (in.take(U'{')) {
      skip_spaces(in);
      read_target(part::again, U'}');
      return;
    }
    const int number = read_group_number();
    if (number == none) {
      in.fail("\\g needs the number or the name of a group");
      return;
    }
    refer(part::again, number, none);
  }

  constexpr void read_k() {
    const char32_t first = in.peek();
    if (first != U'{' && first != U'<' && first != U'\'') {
      in.fail("\\k needs the name of a group");
      return;
    }
    ++in.at;
    if (first == U'{') {
      skip_spaces(in);
    }
    const char32_t quote = first == U'<' ? U'>' : first;
    refer(part::again, none, read_name(in, out, first == U'{' ? U'}' : quote));
  }

  // What begins with a parenthesis

  /// Begins a group about which one character says everything.
  constexpr bool begin_group(char32_t kind) {
    switch (kind) {
    case U':':
      out.begin(part::branch);
      return true;
    case U'|':
      out.begin(part::branch, out.newest, out.newest);
      return true;
    case U'>':
      out.begin(part::atomic);
      return true;
    case U'=':
      out.begin(part::look);
      return true;
    case U'!':
      out.begin(part::look, none, none, negative);
      return true;
    default:
      return false;
    }
  }

  /// Reads the rest of a comment. (?# has been read.
  constexpr void read_comment() {
    while (!in.ended() && in.peek() != U')') {
      ++in.at;
    }
    in.need(U')', "the ) of a comment is missing");
  }

  /// Begins a group that has nothing behind its (.
  constexpr void begin_plain() {
    if ((out.mode & plain_groups) != 0) {
      out.begin(part::branch);
    } else {
      out.begin(part::group, out.newest + 1);
    }
  }

  constexpr void read_parenthesis() {
    if (in.peek() == U'*') {
      in.fail("notre has no verbs such as (*FAIL)");
      return;
    }
    if (!in.take(U'?')) {
      begin_plain();
      return;
    }
    const char32_t kind = in.peek();
    ++in.at;
    if (begin_group(kind)) {
      return;
    }
    switch (kind) {
    case U'#':
      read_comment();
      return;
    case U'<':
      read_angle();
      return;
    case U'\'':
      begin_named(U'\'');
      return;
    case U'P':
      read_python();
      return;
    case U'&':
      refer(part::call, none, read_name(in, out, U')'));
      return;
    case U'R':
      in.need(U')', "(?R has to end here");
      refer(part::call, 0, none);
      return;
    case U'(':
      read_condition();
      return;
    case U'C':
      read_callout();
      return;
    default:
      --in.at;
      read_call_or_options();
      return;
    }
  }

  constexpr void read_angle() {
    if (in.take(U'=')) {
      out.begin(part::look, none, none, behind);
      return;
    }
    if (in.take(U'!')) {
      out.begin(part::look, none, none, behind | negative);
      return;
    }
    begin_named(U'>');
  }

  constexpr void begin_named(char32_t last) {
    const int place = in.at;
    const int name = read_name(in, out, last);
    const int number = out.newest + 1;
    const int known = out.find_name(name).number;
    if (known != 0 && known != number) {
      in.object("another group has this name", in.at - place);
    }
    const int other = out.name_of(number);
    if (other != none && !is_same_name(out.units + other, out.units + name)) {
      in.fail("this group has another name in a branch before", in.at - place);
    }
    out.begin(part::group, number, name);
  }

  /// (?P<name>...), (?P>name) and (?P=name) come from Python.
  constexpr void read_python() {
    if (in.take(U'<')) {
      begin_named(U'>');
      return;
    }
    if (in.take(U'>')) {
      refer(part::call, none, read_name(in, out, U')'));
      return;
    }
    in.need(U'=', "(?P needs <, > or = behind it");
    refer(part::again, none, read_name(in, out, U')'));
  }

  constexpr void read_call_or_options() {
    const int number = read_group_number();
    if (number != none) {
      in.need(U')', "the number has to end here");
      refer(part::call, number, none);
      return;
    }
    read_options();
  }

  /// Whether the options that come next are for a group only, as in (?i:a).
  constexpr bool has_group_behind() const {
    cursor ahead = in;
    while (!ahead.ended() && ahead.peek() != U')' && ahead.peek() != U':') {
      ++ahead.at;
    }
    return ahead.peek() == U':';
  }

  /// Reads options, as in (?i), (?im-s:a) or (?^m). Those behind a - go off,
  /// and a ^ puts off all that can be on, except for U.
  constexpr void read_options() {
    if constexpr (reads_like_ctre) {
      if (in.peek() == U')') {
        in.fail("an option is missing here");
        return;
      }
    }
    if (has_group_behind()) {
      out.begin(part::branch); // When it ends, the options do, too.
    }
    const bool starts_anew = in.take(U'^');
    for (const mode_word &one : mode_words) {
      if (starts_anew && one.on != takes_few) {
        out.switch_mode(one, false);
      }
    }
    bool on = true;
    unsigned chosen = 0;
    while (!in.ended() && in.peek() != U')' && in.peek() != U':') {
      if (on && !starts_anew && in.take(U'-')) {
        on = false;
        chosen = 0;
      } else if (!read_option(on, chosen)) {
        in.fail("there is no such group or option");
        return;
      }
    }
    if (!in.take(U':')) {
      in.need(U')', "the ) behind the options is missing");
      out.settle(); // so that no quantifier can come
    }
  }

  /// Reads an option. To CTRE, (?c) is what (?-i) is to PCRE2. One that these
  /// options have chosen already changes nothing, such as the last x of (?xxx).
  constexpr bool read_option(bool on, unsigned &chosen) {
    if (on && in.take(U'c')) {
      out.switch_mode('i', false);
      return true;
    }
    for (const mode_word &one : mode_words) {
      if (!in.take_word(one.word)) {
        continue;
      }
      if ((chosen & one.on) != one.on) {
        out.switch_mode(one, on);
      }
      chosen |= one.on;
      return true;
    }
    return false;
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
      const int inside = out.depth + 1;
      read_parenthesis();
      // Another condition may have begun a look, but that one is its own.
      if (out.depth != inside || out.top().kind != part::look) {
        in.fail("only a group or a look can be a condition");
      }
      return;
    }
    const int number = read_group_number();
    if (number != none) {
      in.need(U')', "the number has to end here");
      begin_test(number, none);
    } else if (in.take(U'<')) {
      read_quoted_condition(U'>');
    } else if (in.take(U'\'')) {
      read_quoted_condition(U'\'');
    } else if (in.take_word("R&")) {
      begin_test(none, read_name(in, out, U')'), in_call | by_name);
    } else {
      read_word_condition();
    }
  }

  constexpr void read_quoted_condition(char32_t end) {
    const int name = read_name(in, out, end);
    in.need(U')', "the condition has to end here");
    begin_test(none, name);
  }

  /// Reads DEFINE, R, R1 or the name of a group.
  constexpr void read_word_condition() {
    cursor call = in;
    const int name = read_name(in, out, U')');
    if (is_same_name(out.units + name, U"DEFINE")) {
      out.begin(part::define);
      return;
    }
    if (call.take(U'R')) {
      const int called = read_number(call);
      if (call.take(U')')) {
        begin_test(called == none ? 0 : called, name, in_call);
        return;
      }
    }
    begin_test(none, name);
  }

  constexpr void begin_test(int number, int name, int traits = 0) {
    out.begin(part::test, number, name, traits);
    out.top().at = began;
  }
};

} // namespace notre::detail

#endif
