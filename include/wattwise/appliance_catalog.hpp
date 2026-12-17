#pragma once
#include "wattwise/appliance.hpp"
#include <vector>
namespace wattwise {
enum class DatasetClass { synthetic, household };
class DatasetContext {
public:
    explicit DatasetContext(DatasetClass classification);
    DatasetClass classification() const noexcept { return classification_; }
    const char* label() const noexcept;
private:
    const DatasetClass classification_;
};
class ApplianceCatalog {
public:
    static constexpr std::size_t max_records = 1000;
    explicit ApplianceCatalog(DatasetContext context) : context_(context) {}
    ApplianceCatalog(const ApplianceCatalog&) = delete;
    ApplianceCatalog& operator=(const ApplianceCatalog&) = delete;
    const DatasetContext& context() const noexcept { return context_; }
    const std::vector<Appliance>& records() const noexcept { return records_; }
    int high_water() const noexcept { return high_water_; }
    int add(std::string name, std::string category, double power, int quantity, double hours);
    const Appliance* find(int id) const noexcept;
    bool edit(int id, std::string name, std::string category, double power, int quantity, double hours);
    bool remove(int id);
private:
    // Test-only friend permits seeding an empty catalog near the ID limit.
    friend struct CatalogTestAccess;
    friend class DatasetRepository;
    const DatasetContext context_;
    std::vector<Appliance> records_;
    int high_water_ = 0;
};
}
