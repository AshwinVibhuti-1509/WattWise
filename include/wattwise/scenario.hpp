#pragma once
#include "wattwise/repositories.hpp"
#include <optional>
namespace wattwise {
struct Override { int id; double hours; };
struct ScenarioRow { int id; std::string name; double original_hours,revised_hours,original_kwh,revised_kwh; };
struct ScenarioBilling { double original,revised,saved; };
struct Scenario { std::string dataset_id,dataset_class; int days; std::vector<ScenarioRow> rows; double original,revised,saved; std::optional<double> reduction; std::optional<ScenarioBilling> billing; };
Scenario compare(const Metadata& context,const ApplianceCatalog& catalog,int days,const std::vector<Override>& overrides,const Tariff* tariff);
}
