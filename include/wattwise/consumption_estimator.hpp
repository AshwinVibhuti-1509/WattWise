#pragma once
#include "wattwise/appliance.hpp"
#include "wattwise/tariff.hpp"
#include <optional>
namespace wattwise {
// Effective hours are full-power-equivalent daily use, not necessarily clock runtime.
double estimate_consumption(double power_w, int quantity, double effective_hours, int days);
struct EfficiencyComparison {
    double baseline, alternative, saved;
    std::optional<double> reduction_percent, baseline_bill, revised_bill, financial_savings;
};
EfficiencyComparison compare_efficiency(const Appliance& appliance, double alternative_power_w,
    int days, double household_kwh, const Tariff* tariff, bool comparable_service);
struct HouseholdReconciliation {
    double estimated, reported, difference, absolute_difference;
    std::optional<double> deviation_percent;
};
HouseholdReconciliation reconcile_household(double estimated, double reported, int days);
}
