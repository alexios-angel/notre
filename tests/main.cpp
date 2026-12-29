#include "check.hpp"

#include <cstdio>

static check::statement *first = nullptr;
static check::statement **last = &first;

check::statement::statement(const char *in_file, int in_line,
                            const char *as_text, bool (*test)())
    : file(in_file), line(in_line), text(as_text), holds(test), next(nullptr) {
  *last = this;
  last = &next;
}

int main() {
  int count = 0;
  int wrong = 0;
  for (const check::statement *one = first; one != nullptr; one = one->next) {
    ++count;
    if (one->holds())
      continue;
    ++wrong;
    std::printf("%s:%d: doesn't hold when it runs: %s\n", one->file, one->line,
                one->text);
  }
  std::printf("%d of %d statements hold\n", count - wrong, count);
  if (count == 0)
    return 77; // Skipped: the compiler is too old for all of this test.
  return wrong == 0 ? 0 : 1;
}
