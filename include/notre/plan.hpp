#ifndef NOTRE_PLAN_HPP
#define NOTRE_PLAN_HPP

#include "rivals.hpp"

// Finds out how a pattern can be matched at run time. The machine is ready to
// go back at every turn, but most parts of most patterns never need that:
//
// - The next character decides. In [a-z]+[0-9] nothing but a letter can begin
//   another round, and no letter can come behind the loop.
// - A few characters decide. When 25[0-5] in 25[0-5]|2[0-4][0-9] has matched,
//   the other branch can't.
// - Nothing can fail behind the part. In a search for ab|abc, the first branch
//   that matches is the one that counts.
// - All ways through the part end at the same place. (?:a|ab|b)+ takes only
//   letters that can't come behind it when a digit does.
//
// The plan says this for every part. All of it is worked out while compiling.

namespace notre::detail {

/// Makes the plans for all parts of a pattern.
struct planner {
  const program &code;
  part_plan *plans; ///< one for every part
  unsigned char mode;
  bool to_end;
  rivals ways{code, plans, mode, to_end};

  constexpr void make() {
    for (int i = 0; i < code.count.nodes; ++i) {
      plans[i] = look_inside(i);
    }
    for (int i = code.count.nodes - 1; i >= 0; --i) {
      look_behind(i);
    }
    for (int i = 0; i < code.count.nodes; ++i) {
      plans[i].how = settle(i, choose(i));
    }
  }

private:
  // What the parts begin with. Those inside come first.

  constexpr part_plan look_inside(int i) const {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::text:
      return text_of(me);
    case part::dot:
      return one_of(dot_of(me));
    case part::one_of:
      return one_of(characters_of(code, me.a, folds_case(me)));
    case part::cluster:
      return any_cluster();
    case part::loop:
      return rounds_of(me);
    case part::either:
    case part::test:
      return branches_of(me);
    case part::branch:
    case part::atomic:
      return row_of(me.first);
    case part::group:
      return group_of(me);
    case part::again:
      return any_text;
    case part::call:
      return me.b < i ? plans[me.b] : any_text;
    case part::define:
    case part::mode:
    case part::reset:
      return nothing_yet;
    default:
      return {{}, {}, {}, no_length, false, true, false, way::only};
    }
  }

  constexpr bool folds_case(const node &me) const {
    return has_mode(me, mode, folds, keeps_case);
  }

  static constexpr part_plan one_of(const next_set &all) {
    return {all, all, {}, {1, 1}, true, true, false, way::only};
  }

  static constexpr part_plan any_text{
      anything, anything, {}, any_length, false, true, false, way::only,
  };

  /// It can begin with every character, and have any number of them.
  static constexpr part_plan any_cluster() {
    next_set all{};
    all.invert();
    return {all, all, {}, {1, none}, false, true, false, way::only};
  }

  constexpr next_set dot_of(const node &me) const {
    next_set all{};
    if (has_mode(me, mode, dot_line, dot_all)) {
      all.add(code_range{U'\n', U'\n'});
    }
    all.invert();
    return all;
  }

  constexpr part_plan text_of(const node &me) const {
    part_plan my = nothing_yet;
    for (int i = me.a; i < me.a + me.b; ++i) {
      const next_set one = set_of(code.units[i], folds_case(me));
      my.inside.add(one);
      if (i == me.a) {
        my.begins = one;
      }
    }
    my.size = {me.b, me.b};
    my.is_single = me.b == 1 && my.begins.others == share::nothing;
    my.can_fail = me.b > 0;
    return my;
  }

  /// What parts are together, when one comes behind the other.
  constexpr part_plan row_of(int first) const {
    part_plan my = nothing_yet;
    for (int i = first; i >= 0; i = code.nodes[i].next) {
      const part_plan &one = plans[i];
      if (my.can_be_empty()) {
        my.begins.add(one.begins);
      }
      my.inside.add(one.inside);
      my.size = my.size + one.size;
      my.can_fail = my.can_fail || one.can_fail;
      my.is_single = one.is_single && i == first && code.nodes[i].next < 0;
    }
    return my;
  }

  /// A group is never one character, because it also says where it is.
  constexpr part_plan group_of(const node &me) const {
    part_plan my = row_of(me.first);
    my.is_single = false;
    return my;
  }

  constexpr part_plan rounds_of(const node &me) const {
    if (me.b == 0) {
      return nothing_yet;
    }
    part_plan my = row_of(me.first);
    my.size = repeated(my.size, me.a, me.b);
    my.can_fail = my.can_fail && me.a > 0;
    my.is_single = my.is_single && me.a == 1 && me.b == 1;
    return my;
  }

  /// What the branches are together. One of them has to match, but a test with
  /// one branch may also take nothing.
  constexpr part_plan branches_of(const node &me) const {
    part_plan my = nothing_yet;
    for (int i = me.first; i >= 0; i = code.nodes[i].next) {
      const part_plan &one = plans[i];
      const bool is_first = i == me.first;
      my.begins.add(one.begins);
      my.inside.add(one.inside);
      my.size = is_first ? one.size : my.size | one.size;
      my.can_fail = one.can_fail && (is_first || my.can_fail);
      my.is_single = one.is_single && one.begins.others != share::some &&
                     (is_first || my.is_single);
    }
    if (me.kind == part::test && code.nodes[me.first].next < 0) {
      my.size = my.size | no_length;
      my.can_fail = false;
      my.is_single = false;
    }
    return my;
  }

  // What comes behind the parts. Those around them come first.

  constexpr void look_behind(int i) {
    const node &me = code.nodes[i];
    part_plan &my = plans[i];
    if (me.kind == part::branch) {
      my.behind = plans[me.a].behind;
      my.is_sure = plans[me.a].is_sure;
    } else if (me.next >= 0) {
      my.behind = start_of(me.next);
      my.is_sure = plans[me.next].is_sure && !plans[me.next].can_fail;
    } else if (marked(me.next) == i) {
      my.behind = to_end ? only_the_end : anything;
      my.is_sure = !to_end;
    } else {
      look_beyond(marked(me.next), my);
    }
  }

  /// What comes behind the last part inside of another one.
  constexpr void look_beyond(int around, part_plan &my) const {
    const node &outer = code.nodes[around];
    const bool keeps_first = keeps_first_way(outer);
    my.behind = keeps_first ? anything : plans[around].behind;
    my.is_sure = keeps_first || plans[around].is_sure;
    if (outer.kind == part::loop) {
      my.is_sure = my.is_sure && outer.a <= 1;
      if (outer.b != 1) {
        my.behind.add(plans[around].begins);
      }
    }
  }

  /// What can come next where a part begins.
  constexpr next_set start_of(int i) const {
    const node &me = code.nodes[i];
    const part_plan &my = plans[i];
    if (me.kind == part::subject_end || me.kind == part::last_line_end ||
        me.kind == part::line_end) {
      next_set ends = only_the_end;
      if (me.kind == part::last_line_end ||
          has_mode(me, mode, lines, no_lines)) {
        ends.add(code_range{U'\n', U'\n'});
      }
      return ends;
    }
    next_set all = my.begins;
    if (my.can_be_empty()) {
      all.add(my.behind);
    }
    return all;
  }

  // How the parts are matched. Those inside come first.

  constexpr way choose(int i) {
    const node &me = code.nodes[i];
    switch (me.kind) {
    case part::test:
    case part::call:
    case part::callout:
    case part::reset:
      return way::unknown;
    case part::back:
      return me.a == me.b ? way::only : way::unknown;
    case part::again:
      return is_behind_group(i) ? way::only : way::unknown;
    case part::loop:
      return choose_loop(i);
    case part::either:
      return choose_either(i);
    case part::branch:
    case part::group:
    case part::atomic:
    case part::look:
      return choose_row(me.first);
    default:
      return way::only;
    }
  }

  /// Whether a part that wants the text of a group again comes behind it, and
  /// not before or inside of it.
  constexpr bool is_behind_group(int i) const {
    bool found = true;
    for (int k = i; k < code.count.nodes; ++k) {
      found = found && (code.nodes[k].kind != part::group ||
                        code.nodes[k].a != code.nodes[i].a);
    }
    return found;
  }

  /// The harder one of two ways, for the part around them. That a part keeps
  /// its first way makes nothing harder.
  static constexpr way harder(way one, way other) {
    return one > way::first && one > other ? one : other;
  }

  constexpr way choose_row(int first) const {
    way all = way::only;
    for (int i = first; i >= 0; i = code.nodes[i].next) {
      all = harder(plans[i].how, all);
    }
    return all;
  }

  constexpr way choose_loop(int i) {
    const node &me = code.nodes[i];
    const part_plan &my = plans[i];
    const part_plan one = row_of(me.first);
    const way inside = choose_row(me.first);
    const bool never_ends = me.b == none || (me.traits & filled) != 0;
    if (inside == way::unknown || (one.can_be_empty() && never_ends)) {
      return way::unknown;
    }
    if (inside == way::several) {
      return me.b == 1 ? way::several : way::unknown;
    }
    const bool is_decided = me.a == me.b || (me.traits & possessive) != 0 ||
                            my.is_sure || is_followed_up(i) ||
                            (!one.can_be_empty() && keeps_rounds(i, one));
    return is_decided ? way::only : way::several;
  }

  /// Whether a loop never has to give a round back, because what comes behind
  /// it doesn't match there.
  constexpr bool keeps_rounds(int i, const part_plan &one) {
    const bool is_lazy = (code.nodes[i].traits & lazy) != 0;
    return !one.begins.meets(plans[i].behind) ||
           (!is_lazy && !ways.is_wanted_back(i, one.begins)) ||
           !ways.round_may_be_wrong(i);
  }

  /// Whether another loop behind this one would only take again what this one
  /// gives back, as in [0-9]+\.?[0-9]*, and get to the same places.
  constexpr bool is_followed_up(int i) const {
    const node &me = code.nodes[i];
    if (!is_over_single(me, code.nodes, plans) || (me.traits & lazy) != 0) {
      return false;
    }
    const next_set &mine = plans[me.first].begins;
    int k = me.next;
    while (is_optional(k) && !plans[k].begins.meets(mine)) {
      k = code.nodes[k].next;
    }
    return is_optional(k) && !plans[k].behind.meets(mine) &&
           is_over_single(code.nodes[k], code.nodes, plans);
  }

  /// Whether a part is a loop that can take any number of rounds up to its
  /// limit, or none.
  constexpr bool is_optional(int i) const {
    return i >= 0 && code.nodes[i].kind == part::loop && code.nodes[i].a == 0 &&
           (code.nodes[i].traits & possessive) == 0;
  }

  constexpr way choose_either(int i) {
    const node &me = code.nodes[i];
    const part_plan &my = plans[i];
    way all = way::only;
    bool is_decided = true;
    next_set before{};
    for (int k = me.first; k >= 0; k = code.nodes[k].next) {
      const next_set start = start_of(k);
      is_decided = is_decided && (!before.meets(start) || is_clear(i, k));
      before.add(start);
      all = harder(plans[k].how, all);
    }
    return all != way::only || is_decided || my.is_sure || my.is_single
               ? all
               : way::several;
  }

  /// Whether a branch can't match when one before it has.
  constexpr bool is_clear(int either, int branch) {
    const next_set start = start_of(branch);
    bool is_free = true;
    for (int k = code.nodes[either].first; k != branch && is_free;
         k = code.nodes[k].next) {
      is_free =
          !start_of(k).meets(start) ||
          (!plans[k].can_be_empty() && !ways.branch_may_be_wrong(k, branch));
    }
    return is_free;
  }

  /// Several ways are no trouble where only the first one counts.
  constexpr way settle(int i, way how) const {
    if (how != way::several) {
      return how;
    }
    const part kind = code.nodes[i].kind;
    const part_plan &my = plans[i];
    const bool ends_at_one_place =
        !code.count.has(part::again) && !my.inside.meets(my.behind);
    const bool keeps_first = kind == part::atomic || kind == part::look ||
                             my.is_sure || ends_at_one_place ||
                             i == code.count.nodes - 1;
    return keeps_first ? way::first : how;
  }
};

/// The plans for all parts of a pattern.
template <int Nodes> struct part_plans {
  part_plan at[Nodes];
};

/// Makes the plans for the table T. To_end says that the match has to end
/// where the subject ends.
template <const auto &T>
constexpr auto make_plans(unsigned char mode, bool to_end) {
  part_plans<T.count.nodes> all{};
  const auto table = T;
  const program code = table.view();
  planner{code, all.at, mode, to_end}.make();
  return all;
}

} // namespace notre::detail

#endif
