#include "wattwise/consumption_estimator.hpp"
#include "wattwise/energy_calculator.hpp"
#include <cmath>
#include <stdexcept>
namespace wattwise {
namespace {
void period(int days) {
    if (days < 1 || days > 366) throw std::invalid_argument("Expected 1–366 days");
}
double finite(double x) {
    if (!std::isfinite(x)) throw std::overflow_error("Nonfinite derived result");
    return x == 0 ? 0.0 : x;
}
double nonnegative(double x) {
    if (!std::isfinite(x) || x < 0) throw std::invalid_argument("Expected finite nonnegative energy");
    return x == 0 ? 0.0 : x;
}
std::optional<double> percentage(double difference, double denominator) {
    if (denominator == 0) return std::nullopt;
    return finite(difference / denominator * 100.0);
}
}
double estimate_consumption(double power_w, int quantity, double effective_hours, int days) {
    period(days);
    const Appliance candidate(1,"Estimate","Estimate",power_w,quantity,effective_hours);
    return finite(EnergyCalculator::daily(candidate) * days);
}
EfficiencyComparison compare_efficiency(const Appliance& appliance, double alternative_power_w,
    int days, double household_kwh, const Tariff* tariff, bool comparable_service) {
    if (!comparable_service) throw std::invalid_argument("Confirm comparable capacity, service, quantity and effective use");
    household_kwh = nonnegative(household_kwh);
    const double baseline = estimate_consumption(appliance.power_w(),appliance.quantity(),appliance.daily_hours(),days);
    const double alternative = estimate_consumption(alternative_power_w,appliance.quantity(),appliance.daily_hours(),days);
    if (household_kwh < baseline) throw std::invalid_argument("Household total smaller than appliance energy");
    const double revised = finite(household_kwh - baseline + alternative);
    const double saved = finite(baseline - alternative);
    const auto before = estimate_bill(tariff,household_kwh);
    const auto after = estimate_bill(tariff,revised);
    const auto financial = before ? std::optional<double>(finite(*before - *after)) : std::nullopt;
    return {baseline,alternative,saved,percentage(saved,baseline),before,after,financial};
}
HouseholdReconciliation reconcile_household(double estimated, double reported, int days) {
    period(days);
    estimated = nonnegative(estimated);
    reported = nonnegative(reported);
    const double difference = finite(reported-estimated);
    return {estimated,reported,difference,std::abs(difference),percentage(difference,estimated)};
}
}
