#include "Test.h"

int main() {
    for (const auto& c : forge::test::registry()) {
        const int before = forge::test::failures();
        c.body();
        std::cout << (forge::test::failures() == before ? "[ OK ] " : "[FALLO] ") << c.name << "\n";
    }
    std::cout << forge::test::registry().size() << " pruebas, " << forge::test::failures() << " fallos\n";
    return forge::test::failures() == 0 ? 0 : 1;
}
