#include "wattwise/forecast_evaluation.hpp"
#include <cmath>
#include <limits>
#include <stdexcept>
namespace wattwise {
namespace {double checked(long double v){if(!std::isfinite(v)||v>std::numeric_limits<double>::max())throw std::overflow_error("Evaluation result overflow");return static_cast<double>(v);}}
ForecastEvaluation evaluate_predictions(const std::vector<EvaluationPoint>& points,int window){
    if(window<1||points.empty())throw std::invalid_argument("Insufficient evaluation observations or invalid window");
    ForecastEvaluation result;result.window=window;long double mean=0,scale=0,ssq=0,mape=0;std::size_t count=0,eligible=0;
    for(auto p:points){
        if(!std::isfinite(p.actual)||!std::isfinite(p.predicted)||p.actual<0||p.predicted<0)throw std::invalid_argument("Expected finite nonnegative observations");
        const long double e=std::abs(static_cast<long double>(p.actual)-p.predicted);p.absolute_error=checked(e);++count;mean+=(e-mean)/static_cast<long double>(count);
        if(e>0){if(e>scale){const auto ratio=scale/e;ssq=1+ssq*ratio*ratio;scale=e;}else{const auto ratio=e/scale;ssq+=ratio*ratio;}}
        if(p.actual==0)++result.excluded_zero;else{++eligible;const long double ratio=e/static_cast<long double>(p.actual)*100;if(!std::isfinite(ratio))throw std::overflow_error("MAPE overflow");mape+=(ratio-mape)/static_cast<long double>(eligible);}
        result.points.push_back(p);
    }
    result.mae=checked(mean);result.rmse=checked(scale*std::sqrt(ssq/static_cast<long double>(count)));if(eligible)result.mape=checked(mape);return result;
}
ForecastEvaluation backtest(const History& history,const std::string& g,const std::string& source,const std::string& as_of,int window){
    validate_date(as_of);if((g!="daily"&&g!="monthly")||(source!="user_entered_estimate"&&source!="user_reported_meter_derived")||window<1||window>(g=="daily"?365:120))throw std::invalid_argument("Invalid evaluation selection/window");
    auto rows=history;validate_history(rows);History series;const auto target=as_of.substr(0,g=="daily"?10U:7U);
    for(const auto& r:rows)if(r.granularity==g&&r.source==source&&r.period<target)series.push_back(r);
    const auto n=static_cast<std::size_t>(window);std::vector<EvaluationPoint> points;std::size_t gaps=0;
    for(std::size_t i=n;i<series.size();++i){bool consecutive=true;auto expected=series[i].period;double mean=0;std::size_t used=0;
        for(std::size_t j=i;j>i-n;--j){expected=preceding_period(g,expected);if(series[j-1].period!=expected){consecutive=false;break;}++used;mean+=(series[j-1].kwh-mean)/static_cast<double>(used);}
        if(consecutive)points.push_back({series[i].period,series[i].kwh,mean,0});else ++gaps;
    }
    auto result=evaluate_predictions(points,window);result.skipped_gaps=gaps;return result;
}
}
