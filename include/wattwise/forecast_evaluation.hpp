#pragma once
#include "wattwise/history.hpp"
#include <optional>
namespace wattwise {
struct EvaluationPoint { std::string period; double actual, predicted, absolute_error; };
struct ForecastEvaluation { std::vector<EvaluationPoint> points; int window; std::size_t excluded_zero=0, skipped_gaps=0; double mae=0, rmse=0; std::optional<double> mape; };
ForecastEvaluation evaluate_predictions(const std::vector<EvaluationPoint>& points,int window);
ForecastEvaluation backtest(const History& history,const std::string& granularity,const std::string& source,const std::string& as_of,int window);
}
