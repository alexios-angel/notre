// only a match in contiguous text can be a string_view
#include <deque>
#include <notre.hpp>

#ifdef __cpp_lib_concepts
const std::deque<char> text{'4', '2'};
const auto found = notre::search<"\\d+">(text).to_view();
#else
#error "Before C++20: only a match in contiguous text can be a string_view"
#endif
