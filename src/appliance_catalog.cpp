#include "wattwise/appliance_catalog.hpp"
#include <algorithm>
#include <stdexcept>
#include <utility>
namespace wattwise {
DatasetContext::DatasetContext(DatasetClass classification) : classification_(classification) {
    if (classification != DatasetClass::synthetic && classification != DatasetClass::household) throw std::invalid_argument("Invalid dataset classification");
}
const char* DatasetContext::label() const noexcept { return classification_ == DatasetClass::synthetic ? "synthetic" : "household"; }
int ApplianceCatalog::add(std::string name, std::string category, double power, int quantity, double hours) {
    if (records_.size() >= max_records) throw std::length_error("Catalog full");
    if (high_water_ >= Appliance::max_id) throw std::overflow_error("In-session ID space exhausted");
    const int next = high_water_ + 1;
    Appliance candidate(next, std::move(name), std::move(category), power, quantity, hours);
    records_.push_back(std::move(candidate));
    high_water_ = next;
    return next;
}
const Appliance* ApplianceCatalog::find(int id) const noexcept {
    const auto it = std::find_if(records_.begin(), records_.end(), [id](const Appliance& a){return a.id() == id;});
    return it == records_.end() ? nullptr : &*it;
}
bool ApplianceCatalog::edit(int id, std::string name, std::string category, double power, int quantity, double hours) {
    const auto it = std::find_if(records_.begin(), records_.end(), [id](const Appliance& a){return a.id() == id;});
    if (it == records_.end()) return false;
    Appliance candidate(id, std::move(name), std::move(category), power, quantity, hours);
    *it = std::move(candidate);
    return true;
}
bool ApplianceCatalog::remove(int id) {
    const auto it = std::find_if(records_.begin(), records_.end(), [id](const Appliance& a){return a.id() == id;});
    if (it == records_.end()) return false;
    records_.erase(it);
    return true;
}
}
