#pragma once
#include "wattwise/energy_calculator.hpp"
#include <optional>
namespace wattwise {
struct ApplianceShare { int id; std::string name, category; double kwh; std::optional<double> percent; };
struct CategoryShare { std::string category; double kwh; std::optional<double> percent; };
struct Analysis { HouseholdEstimate total; std::vector<ApplianceShare> appliances; std::vector<CategoryShare> categories; };
Analysis analyze(const ApplianceCatalog& catalog,int days);
}
