// Mini marco de pruebas sin dependencias externas.
#pragma once

#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace forge::test {

struct Case {
    const char* name;
    std::function<void()> body;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { registry().push_back({name, std::move(body)}); }
};

} // namespace forge::test

#define FORGE_CONCAT_INNER(a, b) a##b
#define FORGE_CONCAT(a, b) FORGE_CONCAT_INNER(a, b)
#define TEST_CASE(name)                                                                  \
    static void FORGE_CONCAT(test_fn_, __LINE__)();                                      \
    static forge::test::Registrar FORGE_CONCAT(test_reg_, __LINE__)(name, &FORGE_CONCAT(test_fn_, __LINE__)); \
    static void FORGE_CONCAT(test_fn_, __LINE__)()

#define CHECK(cond)                                                                      \
    do {                                                                                 \
        if (!(cond)) {                                                                   \
            ++forge::test::failures();                                                   \
            std::cerr << __FILE__ << ":" << __LINE__ << ": FALLO: " #cond << "\n";       \
        }                                                                                \
    } while (0)
