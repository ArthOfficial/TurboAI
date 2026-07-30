#pragma once

#include <sstream>
#include <stdexcept>
#include <string>

namespace turboai {
namespace test {

typedef void (*TestFunction)();

struct TestCase {
    const char* suite;
    const char* name;
    TestFunction function;
};

class Registrar {
public:
    Registrar(const char* suite, const char* name, TestFunction function);
};

int RunAll();
void Fail(const char* expression, const char* file, int line);

template <typename T, typename U>
void AssertEqual(const T& actual, const U& expected, const char* actualText,
                 const char* expectedText, const char* file, int line) {
    if (!(actual == expected)) {
        std::ostringstream stream;
        stream << actualText << " != " << expectedText;
        throw std::runtime_error(std::string(file) + ":" + std::to_string(line) + ": " + stream.str());
    }
}

}  // namespace test
}  // namespace turboai

#define TEST(suite, name) \
    static void suite##_##name(); \
    static turboai::test::Registrar suite##_##name##_registrar(#suite, #name, suite##_##name); \
    static void suite##_##name()

#define ASSERT_TRUE(expression) \
    do { if (!(expression)) turboai::test::Fail(#expression, __FILE__, __LINE__); } while (false)

#define ASSERT_FALSE(expression) ASSERT_TRUE(!(expression))

#define ASSERT_EQ(actual, expected) \
    turboai::test::AssertEqual((actual), (expected), #actual, #expected, __FILE__, __LINE__)
