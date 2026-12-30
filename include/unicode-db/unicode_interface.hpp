#ifndef NOTRE_UNICODE_INTERFACE_HPP
#define NOTRE_UNICODE_INTERFACE_HPP

#ifndef UNICODE_DB_IN_A_MODULE
#include <string_view>
#endif

// What notre.hpp has to know of the tables of Unicode, which are in
// unicode-db.hpp. Their interface is that of ext-unicode-db, by Corentin Jabot.

namespace uni {

enum class version : unsigned char;
enum class category;
enum class block;
enum class script;
enum class property;

constexpr script cp_script(char32_t c);
constexpr version cp_age(char32_t c);

namespace detail {

/// This type is complete where the tables are.
struct tables;

/// Everything that a character is or isn't.
enum class binary_prop;

template <binary_prop P> constexpr bool get_binary_prop(char32_t c);
template <script S> constexpr bool is_used_in(char32_t c);
template <block B> constexpr bool is_in_block(char32_t c);

/// A property that is true for all letters that have a case, if the given one
/// is only true for one of the cases.
constexpr binary_prop without_case(binary_prop which);

constexpr int find_name(std::string_view list, std::string_view name);
constexpr binary_prop binary_prop_from_string(std::string_view name);
constexpr script script_from_string(std::string_view name);
constexpr block block_from_string(std::string_view name);
constexpr version age_from_string(std::string_view name);

/// A grapheme cluster that is being read: one or more characters that people
/// take for a single one.
struct cluster {
  unsigned followers = ~0U; ///< which classes of characters can come next, as
                            ///< bits. The first character can be any
  bool has_picture = false; ///< a picture was there, and only marks behind it
  bool is_in_flag = false;  ///< the first half of a flag was the last character
};

/// Whether a character belongs to the cluster too. Then it is its last one.
constexpr bool joins(cluster &now, char32_t c);

constexpr bool is_unknown(binary_prop which);
constexpr bool is_unknown(script which);
constexpr bool is_unknown(block which);
constexpr bool is_unassigned(version since);

} // namespace detail
} // namespace uni

#endif
