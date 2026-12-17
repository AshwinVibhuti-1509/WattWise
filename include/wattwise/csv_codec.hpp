#pragma once
#include <string>
#include <vector>
namespace wattwise {
using CsvRows=std::vector<std::vector<std::string>>;
CsvRows parse_csv(const std::string& bytes,const std::vector<std::string>& header);
std::string encode_csv(const std::vector<std::string>& header,const CsvRows& rows);
int csv_integer(const std::string& token,int min,int max);
double csv_number(const std::string& token,double min,double max,bool inclusive=true);
std::string csv_decimal(double value);
}
