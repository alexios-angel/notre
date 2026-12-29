// notre: this range makes its subjects anew
#include <notre.hpp>
#include <string>

/// The names a, aa and aaa.
struct names {
  struct iterator {
    size_t size;

    std::string operator*() const { return std::string(size, 'a'); }
    iterator &operator++() {
      ++size;
      return *this;
    }
    friend bool operator==(iterator left, iterator right) {
      return left.size == right.size;
    }
    friend bool operator!=(iterator left, iterator right) {
      return left.size != right.size;
    }
  };

  iterator begin() const { return {1}; }
  iterator end() const { return {4}; }
};

static constexpr ctll::fixed_string pattern = "a+";

size_t add_sizes(names all) {
  size_t sum = 0;
  for (const auto &match : all | notre::match<pattern>) {
    sum += match.size();
  }
  return sum;
}
