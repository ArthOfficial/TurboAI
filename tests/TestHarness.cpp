#include "TestHarness.h"

#include <iostream>
#include <vector>

namespace turboai {
namespace test {
namespace {

std::vector<TestCase>& Tests() {
    static std::vector<TestCase> tests;
    return tests;
}

}  // namespace

Registrar::Registrar(const char* suite, const char* name, TestFunction function) {
    Tests().push_back(TestCase{suite, name, function});
}

void Fail(const char* expression, const char* file, int line) {
    throw std::runtime_error(std::string(file) + ":" + std::to_string(line) + ": assertion failed: " + expression);
}

int RunAll() {
    int failures = 0;
    for (std::vector<TestCase>::const_iterator it = Tests().begin(); it != Tests().end(); ++it) {
        try {
            it->function();
            std::cout << "PASS " << it->suite << "." << it->name << "\n";
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL " << it->suite << "." << it->name << ": " << error.what() << "\n";
        }
    }
    std::cout << Tests().size() - failures << "/" << Tests().size() << " passed\n";
    return failures == 0 ? 0 : 1;
}

}  // namespace test
}  // namespace turboai
