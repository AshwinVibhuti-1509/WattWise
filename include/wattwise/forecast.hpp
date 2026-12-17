#pragma once
#include "wattwise/history.hpp"
#include "wattwise/repositories.hpp"
namespace wattwise {
struct Forecast { std::string dataset_id, dataset_class, granularity,target,history_source; History used; double kwh; };
Forecast forecast(const Metadata& context,const History& rows,const std::string& granularity,const std::string& source,const std::string& as_of,int window);
}
