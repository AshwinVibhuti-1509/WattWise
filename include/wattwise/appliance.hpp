#pragma once
#include <string>
namespace wattwise {
class Appliance {
public:
    static constexpr int max_id = 2147483647;
    static constexpr int max_quantity = 1000;
    static constexpr double max_power = 1000000.0;
    Appliance(int id, std::string name, std::string category, double power_w, int quantity, double daily_hours);
    Appliance(const Appliance&) = default;
    Appliance& operator=(const Appliance& other);
    Appliance& operator=(Appliance&& other) noexcept;
    int id() const noexcept { return id_; }
    const std::string& name() const noexcept { return name_; }
    const std::string& category() const noexcept { return category_; }
    double power_w() const noexcept { return power_w_; }
    int quantity() const noexcept { return quantity_; }
    double daily_hours() const noexcept { return daily_hours_; }
private:
    int id_;
    std::string name_, category_;
    double power_w_;
    int quantity_;
    double daily_hours_;
};
}
