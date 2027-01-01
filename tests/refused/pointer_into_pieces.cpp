// only a match in contiguous text has a pointer to it
#include <deque>
#include <notre.hpp>

#ifdef __cpp_lib_concepts
const std::deque<char> text{'4', '2'};
const auto found = notre::search<"\\d+">(text).data();
#else
#error "Before C++20: only a match in contiguous text has a pointer to it"
#endif
