#ifndef NOTRE_TESTS_PART_HPP
#define NOTRE_TESTS_PART_HPP

#include <cstddef>
#include <string_view>

/// How a type is called for the linker, and how large it is.
struct layout {
  std::string_view name;
  std::size_t size;
};

template <int Standard> std::size_t size_of_match(std::string_view text);
template <int Standard> layout layout_of_registers();

template <> std::size_t size_of_match<17>(std::string_view text);
template <> std::size_t size_of_match<20>(std::string_view text);
template <> layout layout_of_registers<17>();
template <> layout layout_of_registers<20>();

#endif
