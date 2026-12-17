#pragma once
#include "wattwise/forecast.hpp"
#include "wattwise/forecast_evaluation.hpp"
#include "wattwise/scenario.hpp"
namespace wattwise {
void export_analysis(DatasetRepository& repo,int days,const std::filesystem::path& destination,bool include_bill);
void export_evaluation(DatasetRepository& repo,const std::string& granularity,const std::string& source,const std::string& as_of,int window,const std::filesystem::path& destination);
void export_history(DatasetRepository& repo,const std::filesystem::path& destination);
void export_forecast(DatasetRepository& repo,const Forecast& result,const std::filesystem::path& destination,const Tariff* confirmed_tariff=nullptr);
void export_scenario(DatasetRepository& repo,const Scenario& result,const std::filesystem::path& destination,const Tariff* tariff);
}
