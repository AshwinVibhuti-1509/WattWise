#pragma once
#include "wattwise/csv_codec.hpp"
#include <string>
#include <vector>
namespace wattwise {
struct HistoryRecord { std::string granularity, period, source; double kwh; };
using History = std::vector<HistoryRecord>;
constexpr std::size_t max_history=10000;
void validate_date(const std::string& date);
void validate_history(History& rows);
void require_completed(const HistoryRecord& row,const std::string& as_of);
bool same_key(const HistoryRecord& a,const HistoryRecord& b);
History decode_history(const std::string& bytes);
std::string encode_history(History rows);
std::string preceding_period(const std::string& granularity,const std::string& period);
}
