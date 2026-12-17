#pragma once
#include <optional>
#include <vector>
namespace wattwise {
class Tariff {
public:
    virtual ~Tariff() = default;
    virtual double cost(double kwh) const = 0;
};
class FlatTariff final : public Tariff {
public:
    FlatTariff(double rate, double fixed);
    double cost(double kwh) const override;
    double rate() const noexcept { return rate_; }
    double fixed() const noexcept { return fixed_; }
private:
    double rate_, fixed_;
};
struct TariffSlab { std::optional<double> upper; double rate; };
class ProgressiveTariff final : public Tariff {
public:
    ProgressiveTariff(std::vector<TariffSlab> slabs, double fixed);
    // Copy semantics intentionally also serve rvalues: both objects retain valid slabs.
    ProgressiveTariff(const ProgressiveTariff&) = default;
    ProgressiveTariff& operator=(const ProgressiveTariff&) = default;
    double cost(double kwh) const override;
    const std::vector<TariffSlab>& slabs() const noexcept { return slabs_; }
    double fixed() const noexcept { return fixed_; }
private:
    std::vector<TariffSlab> slabs_;
    double fixed_;
};
std::optional<double> estimate_bill(const Tariff* tariff, double kwh);
}
