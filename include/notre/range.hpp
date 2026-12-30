#ifndef NOTRE_RANGE_HPP
#define NOTRE_RANGE_HPP

#include "iterators.hpp"

// Ranges of matches. A match is found when an iterator comes to it.

namespace notre {

/// Whether a type is one of the ranges here.
template <typename> constexpr bool is_range = false;

/// All matches in a subject.
template <typename BeginIterator, typename EndIterator, typename RE,
          typename ResultIterator = BeginIterator>
struct regex_range {
  BeginIterator _begin;
  EndIterator _end;

  constexpr regex_range(BeginIterator begin, EndIterator end) noexcept
      : _begin{begin}, _end{end} {}

  constexpr NOTRE_FORCE_INLINE auto begin() const noexcept {
    return regex_iterator<BeginIterator, EndIterator, RE, ResultIterator>(
        _begin, _end);
  }
  constexpr auto end() const noexcept { return regex_end_iterator{}; }
};

template <typename... Ts> constexpr bool is_range<regex_range<Ts...>> = true;

/// The pieces of a subject between its matches.
template <typename BeginIterator, typename EndIterator, typename RE,
          typename ResultIterator = BeginIterator>
struct regex_split_range {
  BeginIterator _begin;
  EndIterator _end;

  constexpr regex_split_range(BeginIterator begin, EndIterator end) noexcept
      : _begin{begin}, _end{end} {}

  constexpr NOTRE_FORCE_INLINE auto begin() const noexcept {
    return regex_split_iterator<BeginIterator, EndIterator, RE, ResultIterator>(
        _begin, _end);
  }
  constexpr auto end() const noexcept { return regex_end_iterator{}; }
};

template <typename... Ts>
constexpr bool is_range<regex_split_range<Ts...>> = true;

/// The matches in a range of subjects, one for each subject that has a match.
template <typename Range, typename RE> struct multi_subject_range {
  struct end_iterator {};

  using first_type = decltype(std::declval<const Range &>().begin());
  using last_type = decltype(std::declval<const Range &>().end());

  using subject = decltype(*std::declval<first_type &>());
  static_assert(std::is_reference_v<subject> ||
                    std::is_trivially_destructible_v<subject>,
                "notre: this range makes its subjects anew, so they are gone "
                "before anybody can look at a match in them");

  /// Goes to the next subject that has a match.
  struct iterator : detail::iterator_operators<iterator, end_iterator> {
    using value_type = decltype(RE::exec(*std::declval<first_type &>()));
    using iterator_category = std::forward_iterator_tag;
    using reference = const value_type &;
    using pointer = const value_type *;
    using difference_type = std::ptrdiff_t;

    first_type first{};
    last_type last{};
    value_type current_result{};

    constexpr iterator() noexcept = default;
    constexpr NOTRE_FORCE_INLINE iterator(first_type f, last_type l) noexcept
        : first{f}, last{l}, current_result{find_first()} {}

    constexpr NOTRE_FORCE_INLINE value_type find_first() noexcept {
      for (; first != last; ++first) {
        if (auto found = RE::exec(*first)) {
          return found;
        }
      }
      return {};
    }

    constexpr reference operator*() const & noexcept { return current_result; }
    /// In *it++ the iterator is gone before the match is used.
    constexpr value_type operator*() const && noexcept {
      return current_result;
    }
    constexpr pointer operator->() const noexcept { return &current_result; }

    constexpr NOTRE_FORCE_INLINE iterator &operator++() noexcept {
      ++first;
      current_result = find_first();
      return *this;
    }
    using detail::iterator_operators<iterator, end_iterator>::operator++;

    constexpr first_type position() const noexcept { return first; }
    constexpr bool is_same(const iterator &other) const noexcept {
      return first == other.first;
    }
    constexpr bool is_at_end() const noexcept { return first == last; }
  };

  Range range;

  /// Holds no subjects. A reference to a container always needs one.
  template <typename R = Range,
            typename = std::enable_if_t<!std::is_reference_v<R>>>
  constexpr multi_subject_range() noexcept : range{} {}
  constexpr multi_subject_range(Range r) noexcept : range{r} {}

  constexpr NOTRE_FORCE_INLINE auto begin() const noexcept {
    return iterator{range.begin(), range.end()};
  }
  constexpr auto end() const noexcept { return end_iterator{}; }
};

template <typename... Ts>
constexpr bool is_range<multi_subject_range<Ts...>> = true;

} // namespace notre

#if defined(__cpp_lib_ranges) && __cpp_lib_ranges >= 201911
namespace std::ranges {

template <typename... Ts>
inline constexpr bool enable_borrowed_range<::notre::regex_range<Ts...>> = true;
template <typename... Ts>
inline constexpr bool enable_borrowed_range<::notre::regex_split_range<Ts...>> =
    true;
template <typename Range, typename RE>
inline constexpr bool
    enable_borrowed_range<::notre::multi_subject_range<Range, RE>> =
        enable_borrowed_range<Range>;
template <typename Range, typename RE>
inline constexpr bool enable_view<::notre::multi_subject_range<Range, RE>> =
    true;

} // namespace std::ranges
#endif

#endif
