#include "wattwise/csv_codec.hpp"
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
namespace wattwise {
namespace {
constexpr std::size_t max_bytes=1024*1024;
[[noreturn]] void bad(std::size_t row,const std::string& why){throw std::runtime_error("CSV row "+std::to_string(row)+": "+why);}
void valid_field(const std::string& s){
    for(std::size_t i=0;i<s.size();){
        const auto lead=static_cast<unsigned char>(s[i++]);
        std::uint32_t cp=lead, minimum=0; int extra=0;
        if(lead<=0x7f){}
        else if(lead>=0xc2&&lead<=0xdf){cp=lead&0x1fU;extra=1;minimum=0x80;}
        else if(lead>=0xe0&&lead<=0xef){cp=lead&0x0fU;extra=2;minimum=0x800;}
        else if(lead>=0xf0&&lead<=0xf4){cp=lead&0x07U;extra=3;minimum=0x10000;}
        else throw std::runtime_error("Invalid UTF-8 in CSV");
        for(int j=0;j<extra;++j){if(i==s.size())throw std::runtime_error("Truncated UTF-8 in CSV");const auto b=static_cast<unsigned char>(s[i++]);if((b&0xc0U)!=0x80U)throw std::runtime_error("Invalid UTF-8 continuation in CSV");cp=(cp<<6U)|(b&0x3fU);}
        if(cp<minimum||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))throw std::runtime_error("Invalid UTF-8 code point in CSV");
        if(cp<32||(cp>=127&&cp<=159)||cp==0x2028||cp==0x2029)throw std::runtime_error("CSV control character");
    }
}
std::string quote(const std::string& s){
    valid_field(s); if(s.find_first_of(",\"")==std::string::npos)return s;
    std::string out="\""; for(char c:s){if(c=='\"')out+='\"';out+=c;}return out+'\"';
}
template<class T> T parse_num(const std::string& s){std::istringstream in(s);in.imbue(std::locale::classic());T v{};if(!(in>>v))throw std::runtime_error("Invalid numeric field");in>>std::ws;if(!in.eof())throw std::runtime_error("Trailing numeric characters");return v;}
}
CsvRows parse_csv(const std::string& bytes,const std::vector<std::string>& header){
    if(bytes.size()>max_bytes)throw std::runtime_error("CSV exceeds 1 MiB");
    std::size_t i=bytes.compare(0,3,"\xef\xbb\xbf")==0?3:0;
    CsvRows rows; std::size_t row=1;
    while(i<bytes.size()){
        std::vector<std::string> fields;
        for(;;){
            std::string f;
            if(i<bytes.size()&&bytes[i]=='\"'){
                ++i;bool closed=false;
                while(i<bytes.size()){
                    char c=bytes[i++];if(c=='\"'){if(i<bytes.size()&&bytes[i]=='\"'){++i;f+='\"';}else{closed=true;break;}}else f+=c;
                }
                if(!closed)bad(row,"unterminated quote");
            }else{
                while(i<bytes.size()&&bytes[i]!=','&&bytes[i]!='\n'&&bytes[i]!='\r'){
                    if(bytes[i]=='\"')bad(row,"quote in unquoted field");
                    f+=bytes[i++];
                }
            }
            try{valid_field(f);}catch(const std::exception& e){bad(row,e.what());}fields.push_back(std::move(f));
            if(i==bytes.size())break;
            char c=bytes[i++]; if(c==',')continue;
            if(c=='\r'){if(i==bytes.size()||bytes[i++]!='\n')bad(row,"bare CR");break;}
            if(c=='\n')break;
            bad(row,"characters after closing quote");
        }
        if(fields.size()!=header.size())bad(row,"wrong column count");
        if(row==1){if(fields!=header)bad(row,"unexpected header");}else rows.push_back(std::move(fields));
        ++row;
    }
    if(row==1)bad(1,"missing header");
    return rows;
}
std::string encode_csv(const std::vector<std::string>& header,const CsvRows& rows){
    std::string out;auto append=[&](const auto& r){if(r.size()!=header.size())throw std::runtime_error("Wrong CSV width");for(std::size_t i=0;i<r.size();++i){if(i)out+=',';out+=quote(r[i]);}out+='\n';};
    append(header);for(const auto& r:rows)append(r);if(out.size()>max_bytes)throw std::runtime_error("CSV exceeds 1 MiB");return out;
}
int csv_integer(const std::string& token,int min,int max){valid_field(token);const int v=parse_num<int>(token);if(v<min||v>max)throw std::runtime_error("Integer outside bounds");return v;}
double csv_number(const std::string& token,double min,double max,bool inclusive){
    valid_field(token);const double v=parse_num<double>(token);
    if(!std::isfinite(v)||(inclusive?v<min:v<=min)||v>max)throw std::runtime_error("Number outside bounds");
    const auto first=token.find_first_not_of(' ');
    if(min>=0&&v==0&&first!=std::string::npos&&token[first]=='-'){
        for(std::size_t i=first+1;i<token.size()&&token[i]!='e'&&token[i]!='E';++i)if(token[i]>='1'&&token[i]<='9')throw std::runtime_error("Negative nonzero underflow");
    }
    return v==0?0:v;
}
std::string csv_decimal(double v){if(!std::isfinite(v))throw std::runtime_error("Nonfinite CSV value");std::ostringstream s;s.imbue(std::locale::classic());s<<std::setprecision(std::numeric_limits<double>::max_digits10)<<(v==0?0:v);return s.str();}
}
