// Ends a test as skipped where the processor lacks what its other files were
// compiled for. That comes before anything else that these files do.

#include <cstdlib>

[[gnu::constructor(101)]] static void skip_where_it_would_crash() {
  __builtin_cpu_init();
  if (!__builtin_cpu_supports(NEEDS)) {
    std::_Exit(77);
  }
}
