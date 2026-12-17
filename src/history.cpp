#include "wattwise/history.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <tuple>
namespace wattwise {
namespace {
const std::vector<std::string> header={"granularity","period","source","energy_kwh"};
int digits(const std::string& s,std::size_t pos,std::size_t n){int v=0;for(std::size_t i=pos;i<pos+n;++i){if(s[i]<'0'||s[i]>'9')throw std::invalid_argument("Invalid calendar digits");v=v*10+s[i]-'0';}return v;}
int days(int y,int m){const int lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};return lengths[m-1]+(m==2&&y%4==0&&(y%100!=0||y%400==0)?1:0);}
void validate_period(const std::string& g,const std::string& p){
    if((g!="daily"&&g!="monthly")||p.size()!=(g=="daily"?10U:7U)||p[4]!='-'||(g=="daily"&&p[7]!='-'))throw std::invalid_argument("Expected daily YYYY-MM-DD or monthly YYYY-MM");
    int y=digits(p,0,4),m=digits(p,5,2);if(y<1||m<1||m>12)throw std::invalid_argument("Invalid calendar year/month");
    if(g=="daily"){int d=digits(p,8,2);if(d<1||d>days(y,m))throw std::invalid_argument("Invalid calendar day");}
}
auto key(const HistoryRecord& r){return std::tie(r.granularity,r.period,r.source);}
}
void validate_date(const std::string& date){validate_period("daily",date);}
bool same_key(const HistoryRecord& a,const HistoryRecord& b){return key(a)==key(b);}
void validate_history(History& rows){
    if(rows.size()>max_history)throw std::length_error("History capacity exceeded");
    for(auto& r:rows){validate_period(r.granularity,r.period);if(r.source!="user_reported_meter_derived"&&r.source!="user_entered_estimate")throw std::invalid_argument("Invalid history source");if(!std::isfinite(r.kwh)||r.kwh<0)throw std::invalid_argument("Invalid history energy");if(r.kwh==0)r.kwh=0;}
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return key(a)<key(b);});
    if(std::adjacent_find(rows.begin(),rows.end(),same_key)!=rows.end())throw std::invalid_argument("Duplicate history key");
}
void require_completed(const HistoryRecord& r,const std::string& as_of){validate_date(as_of);validate_period(r.granularity,r.period);if(r.period>=as_of.substr(0,r.period.size()))throw std::invalid_argument("History period not completed as of confirmed date");}
History decode_history(const std::string& bytes){History result;for(const auto& r:parse_csv(bytes,header))result.push_back({r[0],r[1],r[2],csv_number(r[3],0,std::numeric_limits<double>::max())});validate_history(result);return result;}
std::string encode_history(History rows){validate_history(rows);CsvRows result;for(const auto& r:rows)result.push_back({r.granularity,r.period,r.source,csv_decimal(r.kwh)});return encode_csv(header,result);}
std::string preceding_period(const std::string& g,const std::string& p){validate_period(g,p);int y=digits(p,0,4),m=digits(p,5,2),d=g=="daily"?digits(p,8,2):1;
    if(g=="daily"&&d>1)--d;else{if(--m==0){m=12;--y;}if(y<1)throw std::invalid_argument("Period precedes supported calendar");d=days(y,m);}
    std::ostringstream s;s.imbue(std::locale::classic());s<<std::setfill('0')<<std::setw(4)<<y<<'-'<<std::setw(2)<<m;if(g=="daily")s<<'-'<<std::setw(2)<<d;return s.str();}
}
