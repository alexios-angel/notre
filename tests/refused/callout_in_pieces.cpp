// a callout gets a string_view of the subject
#include <deque>
#include <notre.hpp>

#ifdef __cpp_lib_concepts
using watched = notre::with_callouts<ctll::callout<1, [](const auto &) {}>>;
const std::deque<char> text{'4', '2'};
const bool found = notre::search<"\\d+(?C1)", watched>(text);
#else
#error "Before C++20: a callout gets a string_view of the subject"
#endif
