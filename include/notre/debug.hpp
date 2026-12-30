#ifndef NOTRE_DEBUG_HPP
#define NOTRE_DEBUG_HPP

#include "diagnostics.hpp"

// Shows how notre has read a pattern, for when it doesn't match what it should:
//
//   notre::debug::dump_ast<"a(b|c)+\\d">()
//
//   sequence
//     character 'a'
//     + (one or more) greedy
//       capture #1
//         alternation
//           character 'b'
//           character 'c'
//     \d (a digit)

namespace notre {
namespace detail {

/// What the tree calls a part about which there is nothing more to say.
constexpr std::string_view label_of(part kind) {
  constexpr struct {
    part kind;
    std::string_view label;
  } all[]{
      {part::dot, ". (any character)"},
      {part::cluster, "grapheme cluster \\X"},
      {part::either, "alternation"},
      {part::atomic, "atomic group (?>...)"},
      {part::subject_begin, "anchor \\A (subject begin)"},
      {part::subject_end, "anchor \\z (subject end)"},
      {part::search_begin, "anchor \\G (search begin)"},
      {part::last_line_end, "anchor \\Z (subject end, before a final newline)"},
      {part::line_begin, "anchor ^ (begin, or of a line in multiline mode)"},
      {part::line_end, "anchor $ (end, or of a line in multiline mode)"},
      {part::define, "define (?(DEFINE)...)"},
      {part::reset, "match reset \\K"},
  };
  for (const auto &one : all) {
    if (one.kind == kind) {
      return one.label;
    }
  }
  return {};
}

/// Writes the parts of a pattern. Each has a line of its own, two spaces
/// further to the right than the part around it.
struct tree_writer {
  writer &out;
  program code;
  int depth = 0;

  constexpr void write() {
    const int root = code.count.nodes - 1;
    // A link that is less than 0 leads out of a part: ~i is the end of part i.
    for (int i = root; i != marked(root);) {
      if (i >= 0) {
        put_line(i);
        depth += has_line(i) ? 1 : 0;
        i = code.nodes[i].first;
      } else {
        depth -= has_line(marked(i)) ? 1 : 0;
        i = code.nodes[marked(i)].next;
      }
    }
  }

private:
  /// The first part inside, but not one of a kind that has no line. It is less
  /// than 0 when there is none.
  constexpr int first_but(part kind, int i) const {
    const int first = code.nodes[i].first;
    return first >= 0 && code.nodes[first].kind == kind ? code.nodes[first].next
                                                        : first;
  }

  constexpr bool is_branch_of_test(const node &me) const {
    return me.kind == part::branch && code.nodes[me.a].kind == part::test;
  }

  constexpr bool has_line(int i) const {
    const node &me = code.nodes[i];
    if (me.kind == part::back) {
      return false;
    }
    if (me.kind == part::atomic) {
      return me.traits != possessive; // The loop inside says so.
    }
    if ((me.kind == part::branch && !is_branch_of_test(me)) ||
        (me.kind == part::group && me.a == 0)) {
      const int first = first_but(part::back, i);
      return first < 0 || code.nodes[first].next >= 0;
    }
    return true;
  }

  constexpr void put_spaces(int count) {
    for (; count > 0; --count) {
      out.put(' ');
    }
  }

  constexpr void put_line(int i) {
    if (has_line(i)) {
      put_spaces(2 * depth);
      put_part(i);
      out.put('\n');
    }
  }

  constexpr void put_part(int i) {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::text:
      put_text(me);
      return;
    case part::one_of:
      put_set(code.sets[me.a]);
      return;
    case part::loop:
      put_loop(me);
      return;
    case part::branch:
    case part::group:
      put_row(i);
      return;
    case part::look:
      put_look((me.traits & behind) != 0, (me.traits & negative) != 0);
      return;
    case part::word_edge:
      out.put(me.traits == negative ? "not a word boundary \\B"
                                    : "word boundary \\b");
      return;
    case part::again:
    case part::call:
    case part::test:
      put_reference(me);
      return;
    case part::callout:
      if (me.b == none) {
        out.put_all("callout (?C", me.a, ")");
      } else {
        put_name("callout (?C'", me.b, "')");
      }
      return;
    case part::mode:
      out.put_all(me.a > 0 ? "mode switch (?" : "mode switch (?-",
                  static_cast<char>(me.a > 0 ? me.a : -me.a), ")");
      return;
    default:
      out.put(label_of(me.kind));
      return;
    }
  }

  // Characters

  /// Writes a character so that one can read it, also between such quotes.
  constexpr void put_character(char32_t c, char quote) {
    constexpr std::string_view letters = "ntrfv0\\";
    constexpr char32_t characters[]{
        U'\n', U'\t', U'\r', U'\f', U'\v', U'\0', U'\\',
    };
    for (size_t i = 0; i < letters.size(); ++i) {
      if (characters[i] == c) {
        out.put_all('\\', letters[i]);
        return;
      }
    }
    if (c < U' ' || c > U'~') {
      out.put("\\x{");
      out.put(c, 16);
      out.put('}');
      return;
    }
    if (c == static_cast<char32_t>(quote)) {
      out.put('\\');
    }
    out.put(static_cast<char>(c));
  }

  constexpr void put_text(const node &me) {
    if (me.b == 0) {
      out.put("empty");
      return;
    }
    const char quote = me.b == 1 ? '\'' : '"';
    out.put_all(me.b == 1 ? "character " : "string ", quote);
    for (int i = 0; i < me.b; ++i) {
      put_character(code.units[me.a + i], quote);
    }
    out.put(quote);
  }

  constexpr void put_set(const char_set &set) {
    if (set.bare) {
      set_item only = code.items[set.first];
      only.negative = set.negative;
      put_item(only);
      return;
    }
    out.put(set.negative ? "negated set [^...]" : "set [...]");
    for (int i = 0; i < set.count; ++i) {
      out.put('\n');
      put_spaces((2 * depth) + 2);
      put_item(code.items[set.first + i]);
    }
  }

  constexpr void put_item(const set_item &item) {
    if (item.kind == item_kind::escape) {
      put_escape(item.low, item.negative);
      return;
    }
    if (item.kind == item_kind::posix) {
      const auto which = static_cast<char_class>(item.low);
      out.put_all(item.negative ? "[:^" : "[:", name_of_class(which), ":]");
      return;
    }
    if (item.kind == item_kind::property) {
      put_name(item.negative ? "\\P{" : "\\p{", static_cast<int>(item.low),
               "}");
      return;
    }
    if (item.negative) {
      out.put("\\N (not a line end)");
      return;
    }
    out.put(item.low == item.high ? "character '" : "range '");
    put_character(item.low, '\'');
    if (item.low != item.high) {
      out.put("'-'");
      put_character(item.high, '\'');
    }
    out.put('\'');
  }

  static constexpr std::string_view name_of_class(char_class which) {
    for (const posix_class &one : posix_classes) {
      if (one.which == which) {
        return one.name;
      }
    }
    return {};
  }

  /// Writes \d and its like, which are the first classes.
  constexpr void put_escape(char32_t which, bool is_negative) {
    constexpr std::string_view meanings[]{
        "digit",          "word character", "space", "horizontal space",
        "vertical space",
    };
    out.put_all('\\', (is_negative ? "DWSHV" : "dwshv")[which],
                is_negative ? " (not a " : " (a ", meanings[which], ")");
  }

  // Loops, groups, and what names them

  constexpr void put_loop(const node &me) {
    if (me.b == none && me.a < 2) {
      out.put(me.a == 0 ? "* (zero or more)" : "+ (one or more)");
    } else if (me.a == 0 && me.b == 1) {
      out.put("? (optional)");
    } else if (me.b == none) {
      out.put_all("{", me.a, ",} (at least ", me.a, ")");
    } else if (me.a == me.b) {
      out.put_all("{", me.a, "} (exactly ", me.a, ")");
    } else {
      out.put_all("{", me.a, ",", me.b, "}");
    }
    if ((me.traits & lazy) != 0) {
      out.put(" lazy");
    } else {
      out.put((me.traits & possessive) != 0 ? " possessive" : " greedy");
    }
  }

  constexpr void put_row(int i) {
    const node &me = code.nodes[i];
    if (is_branch_of_test(me)) {
      out.put(first_but(part::look, me.a) == i ? "if-matched:" : "else:");
    } else if (me.kind == part::branch || me.a == 0) {
      out.put(first_but(part::back, i) < 0 ? "empty" : "sequence");
    } else {
      out.put_all("capture #", me.a);
      if (me.b != none) {
        put_name(" <", me.b, ">");
      }
    }
  }

  constexpr void put_look(bool is_behind, bool is_negative) {
    out.put_all(is_negative ? "negative " : "",
                is_behind ? "lookbehind (?<" : "lookahead (?",
                is_negative ? "!...)" : "=...)");
  }

  constexpr void put_name(std::string_view before, int name,
                          std::string_view behind) {
    out.put(before);
    for (; code.units[name] != U'\0'; ++name) {
      put_character(code.units[name], '\0');
    }
    out.put(behind);
  }

  /// Writes a part that names a group.
  constexpr void put_reference(const node &me) {
    const bool is_named = (me.traits & by_name) != 0;
    if (me.kind == part::test) {
      put_condition(me, is_named);
    } else if (me.kind == part::again && is_named) {
      put_name("back-reference \\k<", code.nodes[me.b].b, ">");
    } else if (me.kind == part::again) {
      out.put_all("back-reference \\", me.a);
    } else if (is_named) {
      put_name("subroutine (?&", code.nodes[me.b].b, ")");
    } else {
      out.put_all("subroutine (?", me.a, ")");
    }
  }

  constexpr void put_condition(const node &me, bool is_named) {
    if (me.a == none) {
      out.put("conditional on a look");
    } else if ((me.traits & in_call) != 0 && me.a == 0) {
      out.put("conditional on a call");
    } else if ((me.traits & in_call) != 0) {
      out.put_all("conditional on a call of #", me.a);
    } else if (is_named) {
      put_name("conditional on capture <", code.nodes[me.b].b, ">");
    } else {
      out.put_all("conditional on capture #", me.a);
    }
  }
};

template <NOTRE_REGEX_TEMPLATE_COPY_TYPE input>
constexpr void write_tree_of(writer &out) {
  using found = outcome<input>;
  if constexpr (found::is_correct) {
    tree_writer{out, found::pattern.view()}.write();
  } else {
    write_problem_of<input>(out);
  }
}

} // namespace detail

namespace debug {

/// Shows the parts of a pattern as a tree. For a pattern with a mistake it
/// gives the text of error_message().
NOTRE_EXPORT template <NOTRE_REGEX_INPUT_TYPE pattern>
constexpr std::string_view dump_ast() noexcept {
  const auto &text =
      notre::detail::text_of<notre::detail::write_tree_of<pattern>>;
  return {text.data(), text.size() - 1};
}

} // namespace debug
} // namespace notre

#endif
