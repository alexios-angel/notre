// This file is compiled twice, as C++17 and as C++20. STANDARD belongs to the
// names of its functions.
#include "part.hpp"

#include <typeinfo>

#include <notre.hpp>

static constexpr auto nested = ctll::fixed_string("(\\((?:[^()]|(?1))*\\))");

template <> std::size_t size_of_match<STANDARD>(std::string_view text) {
  return notre::search<nested>(text).size();
}

template <> layout layout_of_registers<STANDARD>() {
  using registers = notre::detail::registers<const char *>;
  return {typeid(registers).name(), sizeof(registers)};
}
