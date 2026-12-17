#include "test_support.hpp"
#include "wattwise/input_reader.hpp"
#include "wattwise/energy_calculator.hpp"
#include <sstream>
#include <stdexcept>

void test_numeric_zero(Tests& t) {
    using namespace wattwise;
    const auto accepted = [&](const std::string& token, double expected) {
        std::istringstream in(token + "\n");
        std::ostringstream out;
        InputReader reader(in, out);
        const auto value = reader.number("Hours", 0, 24);
        t.check("WW-D004 accept " + token, value && *value == expected && !std::signbit(*value)
                && out.str().find("Invalid number") == std::string::npos && !reader.ended());
    };
    const auto rejected = [&](const std::string& token) {
        std::istringstream in(token + "\n0.5\n");
        std::ostringstream out;
        InputReader reader(in, out);
        const auto value = reader.number("Hours", 0, 24);
        t.check("WW-D004 reject/retry " + token, value && *value == 0.5
                && out.str().find("Invalid number") != std::string::npos && !reader.ended());
    };
    for (const auto* token : {"-1e-999", "-1e-9999", "-0.25", "  -0.001E-999 ", "-000.010e-9999", "24.01", "-0junk", "0e1x", "-0e", "0 1"}) rejected(token);
    for (const auto* token : {"0", "+0", "-0", "-0.0", "-0.0e10", "-00.000E-9999", "  -0e+17\t", "1e-999", "+1e-9999"}) accepted(token, 0.0);
    accepted("0.125", 0.125);
    accepted("1.25e-1", 0.125);
    accepted("24", 24.0);
    accepted("2.4E1", 24.0);
    const Appliance zero(1, "N", "C", 10, 1, -0.0);
    t.check("WW-D004 direct hours canonical zero", zero.daily_hours() == 0.0 && !std::signbit(zero.daily_hours()));
    t.check("WW-D004 daily canonical zero", EnergyCalculator::daily(zero) == 0.0 && !std::signbit(EnergyCalculator::daily(zero)));
    t.check("WW-D004 period canonical zero", EnergyCalculator::period(zero, 31) == 0.0 && !std::signbit(EnergyCalculator::period(zero, 31)));
    t.rejects<std::invalid_argument>("WW-D004 signed zero power invalid", []{ Appliance a(1,"N","C",-0.0,1,1); });
    ApplianceCatalog catalog(DatasetContext(DatasetClass::synthetic));
    catalog.add("N", "C", 10, 1, 1);
    t.check("WW-D004 domain edit canonical zero and stable ID", catalog.edit(1,"N","C",10,1,-0.0) && catalog.find(1) && catalog.find(1)->daily_hours() == 0.0 && !std::signbit(catalog.find(1)->daily_hours()));
    for (const bool cancel : {true, false}) {
        std::istringstream in(cancel ? "-1e-999\n:cancel\n" : "-1e-999\n");
        std::ostringstream out;
        InputReader reader(in, out);
        const auto value = reader.number("Hours",0,24);
        t.check(cancel ? "WW-D004 cancel after invalid" : "WW-D004 EOF after invalid", !value && reader.ended() == !cancel && out.str().find("Invalid number") != std::string::npos);
    }
}
