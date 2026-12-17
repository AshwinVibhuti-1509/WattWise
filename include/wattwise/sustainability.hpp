#pragma once
#include "wattwise/scenario.hpp"
namespace wattwise {
struct Projection { std::optional<double> annual_energy,annual_cost,baseline_emissions,revised_emissions,saved_emissions; };
// Monthly annualization is opt-in and only supported for a representative 28–31 day period.
Projection project_savings(const Scenario& scenario,bool representative_month,const std::optional<double>& factor);
}
