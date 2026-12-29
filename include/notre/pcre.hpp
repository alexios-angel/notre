#ifndef NOTRE_PCRE_HPP
#define NOTRE_PCRE_HPP

#include "../ctll.hpp"

namespace notre {

/// The syntax of patterns, as a name for ctll::parser.
struct pcre {
  struct mode_case_insensitive : ctll::action {};
  struct mode_case_sensitive : ctll::action {};
  struct mode_singleline : ctll::action {};
  struct mode_multiline : ctll::action {};
  struct mode_not_singleline : ctll::action {}; ///< (?-s)
  struct mode_not_multiline : ctll::action {};  ///< (?-m)
};

} // namespace notre

#endif
