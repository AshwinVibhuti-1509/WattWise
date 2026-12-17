#include "test_support.hpp"
void test_numeric_zero(Tests& t);
int main() {
    Tests t;
    test_appliance(t);
    test_energy(t);
    test_numeric_zero(t);
    std::cout << t.total - t.failed << '/' << t.total << " passed\n";
    return t.failed == 0 ? 0 : 1;
}
