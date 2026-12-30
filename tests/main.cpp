#include "check.hpp"

#include <gmock/gmock.h>
#include <string>

namespace {

/// What one CHECK states.
class statement_test : public testing::Test {
public:
  statement_test(const char *in_file, int in_line, const char *as_text,
                 bool (*test)())
      : file(in_file), line(in_line), text(as_text), holds(test) {}

private:
  const char *file;
  int line;
  const char *text;
  bool (*holds)();

  void TestBody() override {
    if (!holds()) {
      ADD_FAILURE_AT(file, line) << "doesn't hold when it runs: " << text;
    }
  }
};

} // namespace

check::statement::statement(const char *file, int line, const char *text,
                            bool (*holds)()) {
  const std::string path = file;
  const std::size_t begin = path.find_last_of("/\\") + 1;
  const std::string suite = path.substr(begin, path.rfind('.') - begin);
  const std::string name = "line" + std::to_string(line);
  testing::RegisterTest(suite.c_str(), name.c_str(), nullptr, nullptr, file,
                        line, [=]() -> testing::Test * {
                          return new statement_test(file, line, text, holds);
                        });
}

int main(int argc, char **argv) {
  testing::InitGoogleMock(&argc, argv);
  if (testing::UnitTest::GetInstance()->total_test_count() == 0)
    return 77; // Skipped: the compiler is too old for all of this test.
  return RUN_ALL_TESTS();
}
