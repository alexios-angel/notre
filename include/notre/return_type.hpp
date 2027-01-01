#ifndef NOTRE_RETURN_TYPE_HPP
#define NOTRE_RETURN_TYPE_HPP

#include "../ctll/fixed_string.hpp"
#include "id.hpp"
#include "numbers.hpp"
#include "state.hpp"
#include "subject.hpp"

#ifndef NOTRE_IN_A_MODULE
#include <cstddef>
#include <initializer_list>
#include <iosfwd>
#include <optional>
#include <string_view>
#include <type_traits>
#include <utility>
// Compilers need a quarter of all their time for this library to read <string>.
// Only somebody who asks for a std::string needs it, and has it. The others
// have a declaration, which GCC and clang bring with <iosfwd>.
#if !defined(__GLIBCXX__) && !defined(_LIBCPP_VERSION)
#include <string>
#endif
#if defined(__cpp_concepts) && __cpp_concepts >= 202002L
#include <concepts>
#endif
#endif

// What a match gives: the places of the whole match and of its groups, and
// everything that they can be turned into.

namespace notre {
namespace detail {

/// A piece of a subject. The whole match is one, and so is each group.
template <typename Iterator> class captured_text {
  group_state<Iterator> all{};

public:
  /// The type of one character.
  using char_type = typename std::iterator_traits<Iterator>::value_type;

  constexpr captured_text() noexcept = default;

  constexpr explicit captured_text(const group_state<Iterator> &found) noexcept
      : all(found) {}

  /// Where the text begins.
  constexpr Iterator begin() const noexcept { return all.begin; }

  /// Where the text ends.
  constexpr Iterator end() const noexcept { return all.end; }

  /// Whether this is part of the match. If not, it has no text.
  constexpr explicit operator bool() const noexcept { return all.is_set != 0; }

  /// The number of characters.
  constexpr size_t size() const noexcept {
    // Without a text both are It(). Their distance is 0, but older versions of
    // GCC's library say -512 for a deque, or end the program.
    return all.is_set == 0
               ? 0
               : static_cast<size_t>(std::distance(all.begin, all.end));
  }

  /// The number of code units. In UTF-8 a character has up to four of them.
  constexpr size_t unit_size() const noexcept {
    if constexpr (is_utf8<Iterator>) {
      return static_cast<size_t>(all.end.ptr - all.begin.ptr);
    } else {
      return size();
    }
  }

  /// The place of the first character in memory, where the subject has to lie
  /// in one piece. It is null if this isn't part of the match.
  constexpr const char_type *data() const noexcept {
    static_assert(has_pointer<Iterator>,
                  "notre: only a match in contiguous text has a pointer to it. "
                  "to_string() works for all. If your own text is contiguous, "
                  "its iterators have to say so, with iterator_concept = "
                  "std::contiguous_iterator_tag");
    return data_unsafe();
  }

  /// The same for a subject that may lie in pieces.
  constexpr const char_type *data_unsafe() const noexcept {
    static_assert(!is_reverse<Iterator>,
                  "notre: a match that was found backwards has no pointer");
    if constexpr (is_utf8<Iterator>) {
      return all.begin.ptr;
    } else if constexpr (std::is_pointer_v<Iterator>) {
      return all.begin;
    } else {
      return all.is_set != 0 ? address_of(all.begin) : nullptr;
    }
  }

  /// The text as a string_view, for as long as the subject is there.
  constexpr std::basic_string_view<char_type> to_view() const noexcept {
    static_assert(has_pointer<Iterator> || is_utf8<Iterator>,
                  "notre: only a match in contiguous text can be a "
                  "string_view. to_string() works for all. If your own text is "
                  "contiguous, its iterators have to say so, with "
                  "iterator_concept = std::contiguous_iterator_tag");
    return {data_unsafe(), unit_size()};
  }

  /// The same as to_view().
  constexpr std::basic_string_view<char_type> view() const noexcept {
    return to_view();
  }

  /// The text as a string_view, or nothing if this isn't part of the match.
  constexpr std::optional<std::basic_string_view<char_type>>
  to_optional_view() const noexcept {
    if (all.is_set == 0) {
      return std::nullopt;
    }
    return to_view();
  }

  /// A copy of the text.
  constexpr std::basic_string<char_type>
  to_string() const noexcept { // needs #include <string>
    if (all.is_set == 0) {
      return {};
    }
    if constexpr (is_utf8<Iterator>) {
      return {data_unsafe(), unit_size()};
    } else {
      return std::basic_string<char_type>(all.begin, all.end);
    }
  }

  /// The same as to_string().
  constexpr std::basic_string<char_type> str() const noexcept {
    return to_string();
  }

  /// A copy of the text, or nothing if this isn't part of the match.
  constexpr std::optional<std::basic_string<char_type>>
  to_optional_string() const noexcept {
    if (all.is_set == 0) {
      return std::nullopt;
    }
    return to_string();
  }

#if __has_include(<charconv>)
  /// The number that the text says, or 0 if it says none. What std::from_chars
  /// takes behind the number, such as its base, can be given.
  template <typename R = int, typename... Args>
  constexpr R to_number(Args &&...args) const noexcept {
    if constexpr (is_one_piece<Iterator>) {
      return read_number<R>(to_view(), args...);
    } else {
      return read_number_in_pieces<R>(*this, args...);
    }
  }

  /// The same, or nothing if this isn't part of the match.
  template <typename R = int, typename... Args>
  constexpr std::optional<R> to_optional_number(Args &&...args) const noexcept {
    if (all.is_set == 0) {
      return std::nullopt;
    }
    return to_number<R>(args...);
  }
#endif

  constexpr operator std::basic_string_view<char_type>() const noexcept {
    return to_view();
  }
  constexpr explicit operator std::basic_string<char_type>() const noexcept {
    return to_string();
  }
  constexpr
  operator std::optional<std::basic_string_view<char_type>>() const noexcept {
    return to_optional_view();
  }
  // A template, because compilers look into the type of every other conversion,
  // even where nobody wants a std::string.
  template <typename String, typename = std::enable_if_t<std::is_same_v<
                                 String, std::basic_string<char_type>>>>
  constexpr explicit operator std::optional<String>() const noexcept {
    return to_optional_string();
  }

  // A group that isn't part of the match is neither like a text nor unlike it.

  friend constexpr bool
  operator==(const captured_text &left,
             std::basic_string_view<char_type> right) noexcept {
    if constexpr (is_one_piece<Iterator>) {
      return left.all.is_set != 0 && left.to_view() == right;
    } else {
      return left.all.is_set != 0 &&
             compare_text(left.begin(), left.end(), right) == 0;
    }
  }
  friend constexpr bool operator==(std::basic_string_view<char_type> left,
                                   const captured_text &right) noexcept {
    return right == left;
  }
  friend constexpr bool
  operator!=(const captured_text &left,
             std::basic_string_view<char_type> right) noexcept {
    if constexpr (is_one_piece<Iterator>) {
      return left.all.is_set != 0 && left.to_view() != right;
    } else {
      return left.all.is_set != 0 &&
             compare_text(left.begin(), left.end(), right) != 0;
    }
  }
  friend constexpr bool operator!=(std::basic_string_view<char_type> left,
                                   const captured_text &right) noexcept {
    return right != left;
  }

  friend std::ostream &operator<<(std::ostream &out,
                                  const captured_text &text) {
    if constexpr (is_one_piece<Iterator>) {
      return out << text.to_view();
    } else {
      return out << text.to_string(); // <ostream> has <string>
    }
  }
};

// A text in one piece has the order of its string_view, because it turns into
// one. A text in pieces can't, so here is the same order for it.

/// The other side of a text in pieces.
template <typename It>
using beside_pieces = std::enable_if_t<
    !is_one_piece<It>,
    std::basic_string_view<typename std::iterator_traits<It>::value_type>>;

#define NOTRE_ORDER(sign)                                                      \
  template <typename It>                                                       \
  constexpr bool operator sign(const captured_text<It> &left,                  \
                               beside_pieces<It> right) noexcept {             \
    return compare_text(left.begin(), left.end(), right) sign 0;               \
  }                                                                            \
  template <typename It>                                                       \
  constexpr bool operator sign(beside_pieces<It> left,                         \
                               const captured_text<It> &right) noexcept {      \
    return 0 sign compare_text(right.begin(), right.end(), left);              \
  }
NOTRE_ORDER(<)
NOTRE_ORDER(>)
NOTRE_ORDER(<=)
NOTRE_ORDER(>=)
#undef NOTRE_ORDER

template <size_t... Ids> constexpr int find_largest() {
  size_t largest = 0;
  ((largest = Ids > largest ? Ids : largest), ...);
  return static_cast<int>(largest);
}

/// A type, and its place in a list.
template <size_t I, typename T> struct placed {
  using type = T;
};
template <typename Places, typename... Ts> struct placed_types;
template <size_t... Is, typename... Ts>
struct placed_types<std::index_sequence<Is...>, Ts...> : placed<Is, Ts>... {};

/// Finds the type with number I. There is std::tuple_element for that, but the
/// header <tuple> has much more than that to read.
template <size_t I, typename T> placed<I, T> find_type(placed<I, T>);
template <size_t I, typename... Ts>
using type_at = typename decltype(find_type<I>(
    placed_types<std::index_sequence_for<Ts...>, Ts...>()))::type;

} // namespace detail

/// Says that a pattern doesn't match.
struct not_matched_tag_t {};
inline constexpr not_matched_tag_t not_matched;

/// A group of a pattern: its number and, if it has one, its name.
template <size_t Id, typename Name = void> struct captured_content {
  static constexpr size_t id = Id;
  using name = Name;

  /// Whether the group has this name.
  template <typename Text> static constexpr bool is_named(const Text &text) {
    if constexpr (std::is_void_v<Name>) {
      return false;
    } else {
      return Name::name.is_same_as(text);
    }
  }

  /// What the group has matched.
  template <typename Iterator>
  class storage : public detail::captured_text<Iterator> {
  public:
    using name = Name;

    constexpr storage() noexcept = default;
    constexpr explicit storage(
        const detail::captured_text<Iterator> &text) noexcept
        : detail::captured_text<Iterator>(text) {}

    /// The number of the group.
    static constexpr size_t get_id() noexcept { return Id; }
  };
};

/// What a match gives. It is true if there is a match, and can be used like
/// the text of it. The groups of the pattern come out of get().
template <typename Iterator, typename... Captures>
class regex_results : public detail::captured_text<Iterator> {
  using whole = detail::captured_text<Iterator>;
  using view_type = std::basic_string_view<typename whole::char_type>;
  using group_list =
      detail::group_list<Iterator, detail::find_largest<Captures::id...>()>;

  group_list inside{};

public:
  constexpr regex_results() noexcept = default;
  constexpr regex_results(not_matched_tag_t) noexcept {}
  constexpr regex_results(const whole &text, const group_list &groups) noexcept
      : whole(text), inside(groups) {}

  /// How many groups there are, with the whole match.
  static constexpr size_t count() noexcept { return sizeof...(Captures) + 1; }

  /// The group with a number. The whole match has the number 0.
  template <size_t Id> constexpr auto get() const noexcept {
    return select<find({Id == 0, Id == Captures::id...})>();
  }

  /// The group whose name is this type.
  template <typename Name> constexpr auto get() const noexcept {
    return select<find(
        {false, std::is_same_v<Name, typename Captures::name>...})>();
  }

  /// The group with a name.
#if NOTRE_CNTTP_COMPILER_CHECK
  template <ctll::fixed_string Name>
#else
  template <const auto &Name>
#endif
  constexpr auto get() const noexcept {
    return select<find({false, Captures::is_named(Name)...})>();
  }

  /// Whether there is a match.
  constexpr operator bool() const noexcept { return whole::operator bool(); }

  /// Makes this the text between two places. The groups stay.
  constexpr void assign(Iterator begin, Iterator end) noexcept {
    static_cast<whole &>(*this) =
        whole(detail::group_state<Iterator>{begin, end, 1});
  }

  friend constexpr bool operator!=(const regex_results &left,
                                   view_type right) noexcept {
    return !(left == right);
  }
  friend constexpr bool operator!=(view_type left,
                                   const regex_results &right) noexcept {
    return !(right == left);
  }

  // MSVC 14.29 takes `false` for a null pointer, and so for a string_view too.
  template <typename Flag,
            typename = std::enable_if_t<std::is_same_v<Flag, bool>>>
  friend constexpr bool operator==(const regex_results &left,
                                   Flag right) noexcept {
    return static_cast<bool>(left) == right;
  }

private:
  /// The place of the group that is asked for, or the end of the list.
  static constexpr size_t find(std::initializer_list<bool> is_right) {
    size_t i = 0;
    for (const bool found : is_right) {
      if (found) {
        break;
      }
      ++i;
    }
    return i;
  }

  template <size_t I> constexpr auto select() const noexcept {
    static_assert(I < count(),
                  "notre: the pattern has no group with this number or name");
    if constexpr (I < count()) {
      using group = detail::type_at<I, captured_content<0>, Captures...>;
      using result = typename group::template storage<Iterator>;
      if constexpr (I == 0) {
        return result(*this);
      } else {
        return result(whole(inside.groups[group::id - 1]));
      }
    }
  }
};

/// The group with a number, as for a std::tuple.
template <size_t Id, typename Iterator, typename... Captures>
constexpr auto get(const regex_results<Iterator, Captures...> &all) noexcept {
  return all.template get<Id>();
}

template <typename T> inline constexpr bool is_regex_results_v = false;
template <typename Iterator, typename... Captures>
inline constexpr bool is_regex_results_v<regex_results<Iterator, Captures...>> =
    true;

#if defined(__cpp_concepts) && __cpp_concepts >= 202002L
/// What the groups of a match can do.
template <typename T>
concept capture_group = requires(const T &group) {
  { T::get_id() } -> std::same_as<size_t>;
  { group.view() };
  { group.str() };
  { group.to_string() };
  { group.to_view() };
  { group.unit_size() } -> std::same_as<size_t>;
  { group.size() } -> std::same_as<size_t>;
  { static_cast<bool>(group) };
  { group.data() };
  { group.data_unsafe() };
  { group.begin() };
  { group.end() };
};
#endif

#if defined(__cpp_concepts) && __cpp_concepts >= 201907L
/// What a match gives.
template <typename T>
concept capture_groups = is_regex_results_v<T>;
#endif

} // namespace notre

// For structured bindings: auto [whole, first, second] = ...

#ifndef __EDG__
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmismatched-tags"
#endif

template <typename... Captures>
struct std::tuple_size<notre::regex_results<Captures...>>
    : std::integral_constant<std::size_t,
                             notre::regex_results<Captures...>::count()> {};

template <std::size_t N, typename... Captures>
struct std::tuple_element<N, notre::regex_results<Captures...>> {
  using type =
      decltype(std::declval<const notre::regex_results<Captures...> &>()
                   .template get<N>());
};

#ifdef __clang__
#pragma clang diagnostic pop
#endif
#endif

#endif
