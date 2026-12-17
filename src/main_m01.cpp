#include "wattwise/appliance_catalog.hpp"
#include "wattwise/energy_calculator.hpp"
#include "wattwise/input_reader.hpp"
#include <exception>
#include <iomanip>
#include <iostream>
#include <locale>
namespace {
using namespace wattwise;
void label(const ApplianceCatalog& c) {
    std::cout << "Dataset: " << c.context().label() << " | appliance_estimate | not verified meter readings\n";
}
void list(const ApplianceCatalog& c) {
    label(c);
    if (c.records().empty()) std::cout << "No appliances.\n";
    for (const auto& a : c.records()) {
        std::cout << "ID " << a.id() << " | " << a.name() << " | " << a.category() << " | "
                  << std::defaultfloat << std::setprecision(10) << a.power_w() << " W | quantity " << a.quantity() << " | " << a.daily_hours() << " h/day\n";
    }
}
void energy(const ApplianceCatalog& c, int days) {
    const auto result = EnergyCalculator::household_period(c, days);
    label(c);
    std::cout << "Period: " << days << " day(s); constant effective daily usage assumed.\n" << std::fixed << std::setprecision(3);
    for (const auto& a : c.records()) std::cout << "ID " << a.id() << " | " << a.name() << ": " << EnergyCalculator::period(a, days) << " kWh\n";
    std::cout << "Household total: " << result.kwh << " kWh\n" << std::defaultfloat;
}
void record(InputReader& reader, ApplianceCatalog& c, int id) {
    const auto name = reader.text("Name"); if (!name) { std::cout << "Record entry cancelled; no changes.\n"; return; }
    const auto category = reader.text("Category"); if (!category) { std::cout << "Record entry cancelled; no changes.\n"; return; }
    const auto power = reader.number("Rated power (W)", 0, Appliance::max_power, false); if (!power) { std::cout << "Record entry cancelled; no changes.\n"; return; }
    const auto qty = reader.integer("Quantity", 1, Appliance::max_quantity); if (!qty) { std::cout << "Record entry cancelled; no changes.\n"; return; }
    const auto hours = reader.number("Effective daily hours (h/day)", 0, 24); if (!hours) { std::cout << "Record entry cancelled; no changes.\n"; return; }
    if (id == 0) { const int added = c.add(*name, *category, *power, *qty, *hours); std::cout << "Added ID " << added << ".\n"; }
    else if (c.edit(id, *name, *category, *power, *qty, *hours)) std::cout << "Edited ID " << id << ".\n";
}
}
int main() {
    using namespace wattwise;
    std::cout.imbue(std::locale::classic());
    std::cout << "WattWise 0.1.1-dev | session-only; data is not persisted.\n"
                 "Choose dataset: 1 synthetic (demonstration), 2 household (user-provided, not verified).\n";
    InputReader reader(std::cin, std::cout);
    const auto classification = reader.integer("Dataset", 1, 2);
    if (!classification) { std::cout << "No dataset created. Nothing saved.\n"; return 0; }
    ApplianceCatalog catalog(DatasetContext(*classification == 1 ? DatasetClass::synthetic : DatasetClass::household));
    label(catalog);
    while (!reader.ended()) {
        std::cout << "\n1 Add | 2 List | 3 Edit | 4 Remove | 5 Daily | 6 Selected period | 0 Exit\n";
        const auto choice = reader.integer("Menu", 0, 6);
        if (!choice) { if (reader.ended()) break; std::cout << "Cancelled.\n"; continue; }
        if (*choice == 0) break;
        try {
            switch (*choice) {
                case 1: record(reader, catalog, 0); break;
                case 2: list(catalog); break;
                case 3: case 4: {
                    const auto id = reader.integer("ID", 1, Appliance::max_id);
                    if (!id) { std::cout << "Cancelled; no changes.\n"; break; }
                    if (!catalog.find(*id)) { std::cout << "Unknown ID.\n"; break; }
                    if (*choice == 3) record(reader, catalog, *id);
                    else { catalog.remove(*id); std::cout << "Removed ID " << *id << ".\n"; }
                    break;
                }
                case 5: energy(catalog, 1); break;
                case 6: { const auto days = reader.integer("Days", 1, 31); if (days) energy(catalog, *days); else std::cout << "Cancelled.\n"; break; }
                default: break;
            }
        } catch (const std::exception& e) { std::cout << "Operation rejected: " << e.what() << "\n"; }
    }
    std::cout << "Session ended. Records not saved.\n";
    return 0;
}
