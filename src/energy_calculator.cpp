#include "wattwise/energy_calculator.hpp"
#include <cmath>
#include <stdexcept>
namespace wattwise {
namespace {
void check_days(int days) { if (days < 1 || days > 31) throw std::invalid_argument("Days must be 1 to 31"); }
double checked(double value) { if (!std::isfinite(value)) throw std::overflow_error("Nonfinite energy result"); return value; }
}
double EnergyCalculator::daily(const Appliance& a) { return checked(a.power_w() * a.quantity() * a.daily_hours() / 1000.0); }
double EnergyCalculator::period(const Appliance& a, int days) { check_days(days); return checked(daily(a) * days); }
HouseholdEstimate EnergyCalculator::household_daily(const ApplianceCatalog& c) { return household_period(c, 1); }
HouseholdEstimate EnergyCalculator::household_period(const ApplianceCatalog& c, int days) {
    check_days(days);
    double total = 0;
    for (const auto& a : c.records()) total = checked(total + period(a, days));
    return {c.context().classification(), days, total};
}
}
