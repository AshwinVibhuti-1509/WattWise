#pragma once
#include "wattwise/appliance_catalog.hpp"
#include "wattwise/tariff.hpp"
#include "wattwise/history.hpp"
#include <filesystem>
#include <memory>
namespace wattwise {
struct Metadata { std::string id; DatasetClass classification; int high_water; };
class DatasetRepository {
public:
    static std::unique_ptr<DatasetRepository> create(const std::filesystem::path& directory, DatasetClass classification);
    static std::unique_ptr<DatasetRepository> open(const std::filesystem::path& directory);
    // Explicit recovery: never promote metadata backups.
    static std::unique_ptr<DatasetRepository> recover_records(const std::filesystem::path& directory);
    static std::unique_ptr<DatasetRepository> recover_tariff(const std::filesystem::path& directory);
    static std::unique_ptr<DatasetRepository> recover_history(const std::filesystem::path& directory);
    static std::vector<Appliance> diagnostic_records(const std::filesystem::path& directory,bool backup);
    static std::unique_ptr<DatasetRepository> replacement(const std::filesystem::path& source,const std::filesystem::path& destination,bool copy_backup,bool copy_rows);
    const ApplianceCatalog& catalog() const noexcept { return *catalog_; }
    const Metadata& metadata() const noexcept { return metadata_; }
    const Tariff* tariff() const noexcept { return tariff_.get(); }
    bool frozen() const noexcept { return frozen_; }
    int add(std::string name,std::string category,double power,int quantity,double hours);
    bool edit(int id,std::string name,std::string category,double power,int quantity,double hours);
    bool remove(int id);
    void configure(std::unique_ptr<Tariff> tariff);
    void verify_saved();
    // Preflight only: validate both final and staging destinations, without writes.
    std::filesystem::path report_destination(const std::filesystem::path& destination) const;
    const History& history() const noexcept { return history_; }
    void add_history(HistoryRecord row,const std::string& as_of);
    void edit_history(const HistoryRecord& key,double kwh,const std::string& as_of);
    void remove_history(const HistoryRecord& key);
private:
    DatasetRepository(std::filesystem::path directory,Metadata metadata,std::vector<Appliance> rows,std::unique_ptr<Tariff> tariff);
    void verify_current();
    void save_rows(std::vector<Appliance> rows);
    std::filesystem::path directory_;
    Metadata metadata_;
    std::unique_ptr<ApplianceCatalog> catalog_;
    std::unique_ptr<Tariff> tariff_;
    std::string metadata_bytes_, appliance_bytes_, tariff_bytes_;
    History history_;
    std::string history_bytes_;
    void save_history(History rows);
    bool frozen_=false;
};
}
