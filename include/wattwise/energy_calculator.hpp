#pragma once
#include "wattwise/appliance_catalog.hpp"
namespace wattwise {
struct HouseholdEstimate {
    DatasetClass classification;
    int days;
    double kwh;
    static constexpr const char* source = "appliance_estimate";
};
class EnergyCalculator {
public:
    static double daily(const Appliance& appliance);
    static double period(const Appliance& appliance, int days);
    static HouseholdEstimate household_daily(const ApplianceCatalog& catalog);
    static HouseholdEstimate household_period(const ApplianceCatalog& catalog, int days);
};
}
