#ifndef NOTRE__PLACE__HPP
#define NOTRE__PLACE__HPP

#include "sets.hpp"
#include "subject.hpp"

// What the machine can ask about the characters at a place of a subject.

namespace notre::detail {

/// What is asked of a match.
struct options {
  unsigned char mode; ///< the mode of parts that don't say it themselves
  bool to_end;        ///< the match has to end where the subject ends
  bool not_empty;     ///< there is no empty match where the search begins
};

/// Text is the subject.
template <typename Text> struct place {
  using iterator = typename Text::iterator;

  const program &code;
  const Text &text;
  options how;
  iterator here;

  /// Whether a mode is on for a part, which may say so itself.
  constexpr bool has_mode(const node &me, int on, int off) const {
    return ((me.mode & (on | off)) != 0 ? me.mode & on : how.mode & on) != 0;
  }

  /// Whether a part that is one character is the next one.
  constexpr bool fits(int i) const {
    const node &me = code.nodes[i];
    const char32_t c = code_of(*here);
    switch (me.kind) {
    case part::dot:
      return c != U'\n' || !has_mode(me, dot_line, dot_all);
    case part::one_of:
      return is_in_set(code, me.a, c, has_mode(me, folds, keeps_case));
    default:
      return is_same(c, code.units[me.a], has_mode(me, folds, keeps_case));
    }
  }

  /// Goes behind the text of a part, if that is here.
  constexpr bool take_text(const node &me) {
    const bool any_case = has_mode(me, folds, keeps_case);
    for (int i = me.a; i < me.a + me.b; ++i) {
      if (here == text.end ||
          !is_same(code_of(*here), code.units[i], any_case)) {
        return false;
      }
      ++here;
    }
    return true;
  }

  /// Goes behind the same text as that between two places, if that is here.
  constexpr bool take_again(const node &me, iterator from, iterator last) {
    const bool any_case = has_mode(me, folds, keeps_case);
    for (; from != last; ++from) {
      if (here == text.end ||
          !is_same(code_of(*here), code_of(*from), any_case)) {
        return false;
      }
      ++here;
    }
    return true;
  }

  constexpr bool is_last_line_end() const {
    iterator after = here;
    return here == text.end || (is_at_line_end() && ++after == text.end);
  }

  constexpr bool is_line_begin(const node &me) const {
    return here == text.begin || (has_mode(me, lines, no_lines) &&
                                  here != text.end && is_behind_line_end());
  }

  constexpr bool is_line_end(const node &me) const {
    return here == text.end ||
           (has_mode(me, lines, no_lines) && is_at_line_end());
  }

  constexpr bool is_word_edge(const node &me) const {
    bool is_before = false;
    if (here != text.begin) {
      iterator before = here;
      text.step_back(before);
      is_before = is_in_word(me, before);
    }
    const bool is_after = here != text.end && is_in_word(me, here);
    return (is_before != is_after) != ((me.traits & negative) != 0);
  }

private:
  constexpr bool is_at_line_end() const { return code_of(*here) == U'\n'; }

  constexpr bool is_behind_line_end() const {
    iterator before = here;
    text.step_back(before);
    return code_of(*before) == U'\n';
  }

  constexpr bool is_in_word(const node &me, iterator at) const {
    return me.a == none ? is_word(code_of(*at))
                        : is_in_set(code, me.a, code_of(*at),
                                    has_mode(me, folds, keeps_case));
  }
};

} // namespace notre::detail

#endif
