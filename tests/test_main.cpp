#include <gtest/gtest.h>

#include <exception>
#include <iostream>
#include <string>
#include <vector>

namespace testing {
namespace {
int* CurrentFailureCount() {
  static int count = 0;
  return &count;
}
}  // namespace

std::vector<TestCase>& Registry() {
  static std::vector<TestCase> tests;
  return tests;
}

bool RegisterTest(const std::string& name, TestFunc func) {
  Registry().push_back({name, func});
  return true;
}

void AddFailure(const char* file, int line, const std::string& message) {
  ++(*CurrentFailureCount());
  std::cerr << file << ":" << line << ": " << message << '\n';
}

int RunAllTests() {
  int failed_tests = 0;
  for (const auto& test : Registry()) {
    *CurrentFailureCount() = 0;
    std::cout << "[ RUN      ] " << test.name << '\n';
    try {
      test.func();
    } catch (const AssertionFailure&) {
    } catch (const std::exception& error) {
      AddFailure(__FILE__, __LINE__,
                 std::string("Unhandled exception: ") + error.what());
    } catch (...) {
      AddFailure(__FILE__, __LINE__, "Unhandled non-standard exception");
    }

    if (*CurrentFailureCount() == 0) {
      std::cout << "[       OK ] " << test.name << '\n';
    } else {
      ++failed_tests;
      std::cout << "[  FAILED  ] " << test.name << '\n';
    }
  }

  std::cout << Registry().size() << " tests run, " << failed_tests
            << " failed\n";
  return failed_tests == 0 ? 0 : 1;
}

}  // namespace testing

int main() { return testing::RunAllTests(); }
