#ifndef TESTS_GTEST_GTEST_H_
#define TESTS_GTEST_GTEST_H_

#include <cmath>
#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace testing {

using TestFunc = void (*)();

struct TestCase {
  std::string name;
  TestFunc func;
};

class AssertionFailure : public std::runtime_error {
 public:
  explicit AssertionFailure(const std::string& message)
      : std::runtime_error(message) {}
};

std::vector<TestCase>& Registry();
bool RegisterTest(const std::string& name, TestFunc func);
int RunAllTests();
void AddFailure(const char* file, int line, const std::string& message);

template <typename T>
typename std::enable_if<!std::is_enum<T>::value, std::string>::type Describe(
    const T& value) {
  std::ostringstream out;
  out << value;
  return out.str();
}

template <typename T>
typename std::enable_if<std::is_enum<T>::value, std::string>::type Describe(
    const T& value) {
  std::ostringstream out;
  out << static_cast<typename std::underlying_type<T>::type>(value);
  return out.str();
}

inline std::string Describe(const std::string& value) { return value; }

template <typename Expected, typename Actual>
void ExpectEq(const Expected& expected, const Actual& actual, const char* file,
              int line, const char* expected_expr, const char* actual_expr,
              bool fatal) {
  if (!(expected == actual)) {
    std::ostringstream message;
    message << "Expected equality of " << expected_expr << " and "
            << actual_expr << " (" << Describe(expected) << " vs "
            << Describe(actual) << ")";
    AddFailure(file, line, message.str());
    if (fatal) {
      throw AssertionFailure(message.str());
    }
  }
}

template <typename Expected, typename Actual>
void ExpectNe(const Expected& expected, const Actual& actual, const char* file,
              int line, const char* expected_expr, const char* actual_expr,
              bool fatal) {
  if (!(expected != actual)) {
    std::ostringstream message;
    message << "Expected inequality of " << expected_expr << " and "
            << actual_expr;
    AddFailure(file, line, message.str());
    if (fatal) {
      throw AssertionFailure(message.str());
    }
  }
}

template <typename Left, typename Right>
void ExpectLt(const Left& left, const Right& right, const char* file, int line,
              const char* left_expr, const char* right_expr) {
  if (!(left < right)) {
    std::ostringstream message;
    message << "Expected " << left_expr << " < " << right_expr << " ("
            << Describe(left) << " vs " << Describe(right) << ")";
    AddFailure(file, line, message.str());
  }
}

template <typename Left, typename Right>
void ExpectGt(const Left& left, const Right& right, const char* file, int line,
              const char* left_expr, const char* right_expr, bool fatal = false) {
  if (!(left > right)) {
    std::ostringstream message;
    message << "Expected " << left_expr << " > " << right_expr << " ("
            << Describe(left) << " vs " << Describe(right) << ")";
    AddFailure(file, line, message.str());
    if (fatal) {
      throw AssertionFailure(message.str());
    }
  }
}

inline void ExpectTrue(bool value, const char* file, int line,
                       const char* expr) {
  if (!value) {
    std::ostringstream message;
    message << "Expected true: " << expr;
    AddFailure(file, line, message.str());
  }
}

inline void ExpectDoubleEq(double expected, double actual, const char* file,
                           int line, const char* expected_expr,
                           const char* actual_expr) {
  if (expected != actual) {
    std::ostringstream message;
    message << "Expected double equality of " << expected_expr << " and "
            << actual_expr << " (" << expected << " vs " << actual << ")";
    AddFailure(file, line, message.str());
  }
}

inline void ExpectNear(double expected, double actual, double abs_error,
                       const char* file, int line, const char* expected_expr,
                       const char* actual_expr) {
  if (std::fabs(expected - actual) > abs_error) {
    std::ostringstream message;
    message << "Expected " << expected_expr << " and " << actual_expr
            << " to be within " << abs_error << " (" << expected << " vs "
            << actual << ")";
    AddFailure(file, line, message.str());
  }
}

inline void ExpectStreq(const char* expected, const char* actual,
                        const char* file, int line) {
  const std::string expected_str = expected == nullptr ? "" : expected;
  const std::string actual_str = actual == nullptr ? "" : actual;
  if (expected_str != actual_str) {
    std::ostringstream message;
    message << "Expected string equality (" << expected_str << " vs "
            << actual_str << ")";
    AddFailure(file, line, message.str());
  }
}

}  // namespace testing

#define TESTS_CONCAT_INNER(a, b) a##b
#define TESTS_CONCAT(a, b) TESTS_CONCAT_INNER(a, b)

#define TEST(test_suite, test_name)                                           \
  void TESTS_CONCAT(test_suite, TESTS_CONCAT(_, test_name))();                \
  namespace {                                                                 \
  const bool TESTS_CONCAT(test_suite,                                         \
                          TESTS_CONCAT(_, TESTS_CONCAT(test_name, _reg))) =  \
      ::testing::RegisterTest(                                                \
          #test_suite "." #test_name,                                        \
          &TESTS_CONCAT(test_suite, TESTS_CONCAT(_, test_name)));             \
  }                                                                           \
  void TESTS_CONCAT(test_suite, TESTS_CONCAT(_, test_name))()

#define EXPECT_EQ(expected, actual)                                           \
  ::testing::ExpectEq((expected), (actual), __FILE__, __LINE__, #expected,    \
                      #actual, false)

#define ASSERT_EQ(expected, actual)                                           \
  ::testing::ExpectEq((expected), (actual), __FILE__, __LINE__, #expected,    \
                      #actual, true)

#define ASSERT_NE(expected, actual)                                           \
  ::testing::ExpectNe((expected), (actual), __FILE__, __LINE__, #expected,    \
                      #actual, true)

#define EXPECT_TRUE(expr) ::testing::ExpectTrue((expr), __FILE__, __LINE__, #expr)

#define EXPECT_LT(left, right)                                                \
  ::testing::ExpectLt((left), (right), __FILE__, __LINE__, #left, #right)

#define EXPECT_GT(left, right)                                                \
  ::testing::ExpectGt((left), (right), __FILE__, __LINE__, #left, #right)

#define ASSERT_GT(left, right)                                                \
  ::testing::ExpectGt((left), (right), __FILE__, __LINE__, #left, #right, true)

#define EXPECT_DOUBLE_EQ(expected, actual)                                    \
  ::testing::ExpectDoubleEq((expected), (actual), __FILE__, __LINE__,         \
                            #expected, #actual)

#define EXPECT_NEAR(expected, actual, abs_error)                              \
  ::testing::ExpectNear((expected), (actual), (abs_error), __FILE__,          \
                        __LINE__, #expected, #actual)

#define EXPECT_STREQ(expected, actual)                                        \
  ::testing::ExpectStreq((expected), (actual), __FILE__, __LINE__)

#define EXPECT_THROW(statement, exception_type)                               \
  do {                                                                        \
    bool tests_caught_expected = false;                                       \
    try {                                                                     \
      statement;                                                              \
    } catch (const exception_type&) {                                         \
      tests_caught_expected = true;                                           \
    } catch (...) {                                                           \
      ::testing::AddFailure(__FILE__, __LINE__,                               \
                            "Expected " #exception_type                      \
                            " but caught a different exception");            \
      tests_caught_expected = true;                                           \
    }                                                                         \
    if (!tests_caught_expected) {                                             \
      ::testing::AddFailure(__FILE__, __LINE__,                               \
                            "Expected exception " #exception_type);          \
    }                                                                         \
  } while (false)

#endif  // TESTS_GTEST_GTEST_H_
