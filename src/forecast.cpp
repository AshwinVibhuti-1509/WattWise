#include "wattwise/forecast.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace wattwise {
Forecast forecast(const Metadata& m,const History& rows,const std::string& g,const std::string& source,const std::string& as_of,int n){
    validate_date(as_of);if((g!="daily"&&g!="monthly")||(source!="user_entered_estimate"&&source!="user_reported_meter_derived")||n<1||n>(g=="daily"?365:120))throw std::invalid_argument("Invalid forecast selection/window");
    auto sorted=rows;validate_history(sorted);const auto target=as_of.substr(0,g=="daily"?10U:7U);auto expected=preceding_period(g,target);History used;
    for(auto it=sorted.rbegin();it!=sorted.rend()&&used.size()<static_cast<std::size_t>(n);++it){if(it->granularity!=g||it->source!=source||it->period>=target)continue;if(it->period!=expected)throw std::invalid_argument("Missing consecutive completed history");used.push_back(*it);if(used.size()<static_cast<std::size_t>(n))expected=preceding_period(g,expected);}
    if(used.size()!=static_cast<std::size_t>(n))throw std::invalid_argument("Insufficient completed history");
    std::reverse(used.begin(),used.end());double mean=0;int count=0;for(const auto& r:used){++count;mean+=(r.kwh-mean)/count;}if(!std::isfinite(mean))throw std::overflow_error("Nonfinite forecast");
    return {m.id,DatasetContext(m.classification).label(),g,target,source,std::move(used),mean};
}
}
