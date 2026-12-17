#pragma once
#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <string>
struct Tests {
    int total = 0, failed = 0;
    void check(const std::string& name, bool ok) {
        ++total; if (!ok) ++failed;
        std::cout << (ok ? "PASS " : "FAIL ") << name << '\n';
    }
    void near(const std::string& name, double value, double expected) {
        check(name, std::isfinite(value) && std::abs(value - expected) <= 1e-10 * std::max(1.0, std::abs(expected)));
    }
    template<class E, class F> void rejects(const std::string& name, F f) {
        bool ok = false; try { f(); } catch (const E&) { ok = true; } catch (...) {} check(name, ok);
    }
};
void test_appliance(Tests& t);
void test_energy(Tests& t);
