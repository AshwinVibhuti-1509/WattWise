#include "wattwise/wasm_bridge.hpp"
#include "wattwise/analytics.hpp"
#include "wattwise/appliance.hpp"
#include "wattwise/appliance_catalog.hpp"
#include "wattwise/consumption_comparison.hpp"
#include "wattwise/consumption_estimator.hpp"
#include "wattwise/csv_codec.hpp"
#include "wattwise/energy_calculator.hpp"
#include "wattwise/forecast.hpp"
#include "wattwise/forecast_evaluation.hpp"
#include "wattwise/history.hpp"
#include "wattwise/repositories.hpp"
#include "wattwise/scenario.hpp"
#include "wattwise/sustainability.hpp"
#include "wattwise/tariff.hpp"
#include "wattwise/tariff_breakdown.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr std::size_t kMaxPayloadBytes = 16U * 1024U * 1024U;
constexpr std::size_t kMaxJsonDepth = 32U;

std::uint64_t g_call_count = 0;
std::uint64_t g_active_allocs = 0;
std::map<std::string, std::uint64_t> g_op_counts;

double finite_or_throw(double v, const char* msg = "Arithmetic overflow or nonfinite value") {
    if (!std::isfinite(v)) {
        throw std::overflow_error(msg);
    }
    return v == 0.0 ? 0.0 : v;
}

std::string json_escape(const std::string& s) {
    std::string out = "\"";
    out.reserve(s.size() + 4U);
    for (char ch : s) {
        const unsigned char c = static_cast<unsigned char>(ch);
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20U) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    out.push_back('\"');
    return out;
}

std::string json_double(double v) {
    const double clean = finite_or_throw(v);
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::setprecision(std::numeric_limits<double>::max_digits10) << clean;
    return oss.str();
}

std::string json_opt_double(const std::optional<double>& v) {
    return v ? json_double(*v) : std::string("null");
}

struct JsonValue {
    enum class Type { Null, Bool, Number, String, Array, Object };
    Type type = Type::Null;
    bool bool_val = false;
    double num_val = 0.0;
    std::string str_val;  // Also holds raw numeric token when type == Number.
    std::vector<JsonValue> arr_val;
    std::vector<std::pair<std::string, JsonValue>> obj_val;

    const JsonValue* find(const std::string& key) const {
        if (type != Type::Object) return nullptr;
        for (const auto& kv : obj_val) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }

    const JsonValue& require(const std::string& key) const {
        const JsonValue* p = find(key);
        if (!p) throw std::invalid_argument("Missing required field: " + key);
        return *p;
    }
};

class JsonParser {
public:
    explicit JsonParser(const char* data, std::size_t len) : data_(data), len_(len), pos_(0) {}

    JsonValue parse() {
        skip_ws();
        JsonValue v = parse_value(0);
        skip_ws();
        if (pos_ != len_) {
            throw std::invalid_argument("Trailing characters after JSON value");
        }
        return v;
    }

private:
    const char* data_;
    std::size_t len_;
    std::size_t pos_;

    void skip_ws() {
        while (pos_ < len_) {
            const char c = data_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                ++pos_;
            } else {
                break;
            }
        }
    }

    char peek() const {
        if (pos_ >= len_) throw std::invalid_argument("Unexpected end of JSON");
        return data_[pos_];
    }

    char get() {
        const char c = peek();
        ++pos_;
        return c;
    }

    static void append_utf8(std::string& out, std::uint32_t cp) {
        if (cp <= 0x7FU) {
            out.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FFU) {
            out.push_back(static_cast<char>(0xC0U | (cp >> 6U)));
            out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
        } else if (cp <= 0xFFFFU) {
            out.push_back(static_cast<char>(0xE0U | (cp >> 12U)));
            out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
        } else if (cp <= 0x10FFFFU) {
            out.push_back(static_cast<char>(0xF0U | (cp >> 18U)));
            out.push_back(static_cast<char>(0x80U | ((cp >> 12U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
        } else {
            throw std::invalid_argument("Invalid Unicode code point");
        }
    }

    std::uint32_t parse_hex4() {
        if (pos_ + 4U > len_) throw std::invalid_argument("Truncated \\u escape");
        std::uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = data_[pos_++];
            val <<= 4U;
            if (c >= '0' && c <= '9') val |= static_cast<std::uint32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') val |= static_cast<std::uint32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') val |= static_cast<std::uint32_t>(c - 'A' + 10);
            else throw std::invalid_argument("Invalid hex escape");
        }
        return val;
    }

    std::string parse_string() {
        if (get() != '\"') throw std::invalid_argument("Expected string");
        std::string out;
        while (pos_ < len_) {
            const char c = get();
            if (c == '\"') return out;
            if (static_cast<unsigned char>(c) < 0x20U) {
                throw std::invalid_argument("Unescaped control character in JSON string");
            }
            if (c == '\\') {
                const char esc = get();
                switch (esc) {
                    case '\"': out.push_back('\"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        std::uint32_t cp = parse_hex4();
                        if (cp >= 0xD800U && cp <= 0xDBFFU) {
                            if (pos_ + 2U > len_ || data_[pos_] != '\\' || data_[pos_ + 1U] != 'u') {
                                throw std::invalid_argument("Unpaired high surrogate");
                            }
                            pos_ += 2U;
                            const std::uint32_t low = parse_hex4();
                            if (low < 0xDC00U || low > 0xDFFFU) {
                                throw std::invalid_argument("Invalid low surrogate");
                            }
                            cp = 0x10000U + (((cp - 0xD800U) << 10U) | (low - 0xDC00U));
                        } else if (cp >= 0xDC00U && cp <= 0xDFFFU) {
                            throw std::invalid_argument("Unpaired low surrogate");
                        }
                        append_utf8(out, cp);
                        break;
                    }
                    default:
                        throw std::invalid_argument("Invalid escape sequence");
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::invalid_argument("Unterminated JSON string");
    }

    JsonValue parse_number() {
        const std::size_t start = pos_;
        if (data_[pos_] == '-') ++pos_;
        if (pos_ >= len_) throw std::invalid_argument("Invalid JSON number");
        if (data_[pos_] == '0') {
            ++pos_;
        } else if (data_[pos_] >= '1' && data_[pos_] <= '9') {
            while (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        } else {
            throw std::invalid_argument("Invalid JSON number");
        }
        if (pos_ < len_ && data_[pos_] == '.') {
            ++pos_;
            if (pos_ >= len_ || data_[pos_] < '0' || data_[pos_] > '9') {
                throw std::invalid_argument("Invalid JSON fraction");
            }
            while (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        }
        if (pos_ < len_ && (data_[pos_] == 'e' || data_[pos_] == 'E')) {
            ++pos_;
            if (pos_ < len_ && (data_[pos_] == '+' || data_[pos_] == '-')) ++pos_;
            if (pos_ >= len_ || data_[pos_] < '0' || data_[pos_] > '9') {
                throw std::invalid_argument("Invalid JSON exponent");
            }
            while (pos_ < len_ && data_[pos_] >= '0' && data_[pos_] <= '9') ++pos_;
        }
        std::string raw(data_ + start, pos_ - start);
        errno = 0;
        char* endp = nullptr;
        const double val = std::strtod(raw.c_str(), &endp);
        if (endp != raw.c_str() + raw.size() || !std::isfinite(val)) {
            throw std::overflow_error("JSON number out of finite double range");
        }
        JsonValue out;
        out.type = JsonValue::Type::Number;
        out.num_val = val;
        out.str_val = std::move(raw);
        return out;
    }

    JsonValue parse_value(std::size_t depth) {
        if (depth > kMaxJsonDepth) throw std::invalid_argument("JSON nesting exceeds depth limit");
        skip_ws();
        const char c = peek();
        if (c == '\"') {
            JsonValue out;
            out.type = JsonValue::Type::String;
            out.str_val = parse_string();
            return out;
        }
        if (c == '{') {
            get();
            JsonValue out;
            out.type = JsonValue::Type::Object;
            skip_ws();
            if (peek() == '}') { get(); return out; }
            for (;;) {
                skip_ws();
                std::string k = parse_string();
                skip_ws();
                if (get() != ':') throw std::invalid_argument("Expected ':' in JSON object");
                JsonValue v = parse_value(depth + 1U);
                out.obj_val.emplace_back(std::move(k), std::move(v));
                skip_ws();
                const char sep = get();
                if (sep == '}') break;
                if (sep != ',') throw std::invalid_argument("Expected ',' or '}' in JSON object");
            }
            return out;
        }
        if (c == '[') {
            get();
            JsonValue out;
            out.type = JsonValue::Type::Array;
            skip_ws();
            if (peek() == ']') { get(); return out; }
            for (;;) {
                out.arr_val.push_back(parse_value(depth + 1U));
                skip_ws();
                const char sep = get();
                if (sep == ']') break;
                if (sep != ',') throw std::invalid_argument("Expected ',' or ']' in JSON array");
            }
            return out;
        }
        if (c == 't') {
            if (pos_ + 4U <= len_ && std::memcmp(data_ + pos_, "true", 4U) == 0) {
                pos_ += 4U;
                JsonValue out;
                out.type = JsonValue::Type::Bool;
                out.bool_val = true;
                return out;
            }
            throw std::invalid_argument("Invalid literal");
        }
        if (c == 'f') {
            if (pos_ + 5U <= len_ && std::memcmp(data_ + pos_, "false", 5U) == 0) {
                pos_ += 5U;
                JsonValue out;
                out.type = JsonValue::Type::Bool;
                out.bool_val = false;
                return out;
            }
            throw std::invalid_argument("Invalid literal");
        }
        if (c == 'n') {
            if (pos_ + 4U <= len_ && std::memcmp(data_ + pos_, "null", 4U) == 0) {
                pos_ += 4U;
                return JsonValue{};
            }
            throw std::invalid_argument("Invalid literal");
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parse_number();
        }
        throw std::invalid_argument("Unexpected token in JSON");
    }
};

std::string trim_ascii(const std::string& s) {
    std::size_t first = 0;
    while (first < s.size() && (s[first] == ' ' || s[first] == '\t' || s[first] == '\r' || s[first] == '\n')) {
        ++first;
    }
    std::size_t last = s.size();
    while (last > first && (s[last - 1U] == ' ' || s[last - 1U] == '\t' || s[last - 1U] == '\r' || s[last - 1U] == '\n')) {
        --last;
    }
    return s.substr(first, last - first);
}

bool is_decimal_token(const std::string& s, bool integer_only) {
    if (s.empty()) return false;
    std::size_t i = 0;
    if (s[i] == '+' || s[i] == '-') ++i;
    if (integer_only) {
        if (i == s.size()) return false;
        while (i < s.size()) {
            if (s[i] < '0' || s[i] > '9') return false;
            ++i;
        }
        return true;
    }
    bool has_digits = false;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
        has_digits = true;
        ++i;
    }
    if (i < s.size() && s[i] == '.') {
        ++i;
        while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
            has_digits = true;
            ++i;
        }
    }
    if (!has_digits) return false;
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
        if (i == s.size()) return false;
        while (i < s.size()) {
            if (s[i] < '0' || s[i] > '9') return false;
            ++i;
        }
    }
    return i == s.size();
}

double parse_strict_number_token(
    const std::string& raw_input,
    double min_val,
    double max_val,
    bool integer_only,
    bool exclusive) {
    const std::string s = trim_ascii(raw_input);
    if (!is_decimal_token(s, false)) {
        throw std::invalid_argument("Enter a complete decimal number");
    }
    if (integer_only && !is_decimal_token(s, true)) {
        throw std::invalid_argument("Expected whole-token integer");
    }
    errno = 0;
    char* endp = nullptr;
    const double v = std::strtod(s.c_str(), &endp);
    if (endp != s.c_str() + s.size() || !std::isfinite(v)) {
        throw std::overflow_error("Arithmetic overflow or nonfinite value");
    }
    if (min_val >= 0.0 && s[0] == '-') {
        for (std::size_t i = 1U; i < s.size() && s[i] != 'e' && s[i] != 'E'; ++i) {
            if (s[i] >= '1' && s[i] <= '9') {
                throw std::invalid_argument("Negative values are not allowed");
            }
        }
    }
    const double clean = v == 0.0 ? 0.0 : v;
    if (clean < min_val || clean > max_val || (exclusive && clean == min_val)) {
        throw std::invalid_argument("Value outside allowed bounds");
    }
    if (integer_only) {
        if (std::floor(clean) != clean || std::abs(clean) > 9007199254740991.0) {
            throw std::invalid_argument("Expected integer");
        }
    }
    return clean;
}

double extract_number(
    const JsonValue& v,
    double min_val = 0.0,
    double max_val = std::numeric_limits<double>::max(),
    bool integer_only = false,
    bool exclusive = false) {
    if (v.type == JsonValue::Type::String) {
        return parse_strict_number_token(v.str_val, min_val, max_val, integer_only, exclusive);
    }
    if (v.type == JsonValue::Type::Number) {
        return parse_strict_number_token(v.str_val, min_val, max_val, integer_only, exclusive);
    }
    throw std::invalid_argument("Expected numeric value");
}

int extract_int(const JsonValue& v, int min_val, int max_val) {
    const double d = extract_number(v, static_cast<double>(min_val), static_cast<double>(max_val), true, false);
    return static_cast<int>(d);
}

std::string extract_string(const JsonValue& v) {
    if (v.type != JsonValue::Type::String) throw std::invalid_argument("Expected text string");
    return v.str_val;
}

bool extract_bool(const JsonValue& v) {
    if (v.type != JsonValue::Type::Bool) throw std::invalid_argument("Expected boolean");
    return v.bool_val;
}

void validate_optional_text(const std::string& raw, bool required, std::string& trimmed_out) {
    // Reuse wattwise::Appliance UTF-8 & control-char validation when non-empty, or check whitespace trimming.
    const std::string t = trim_ascii(raw);
    if (t.empty()) {
        if (required) {
            throw std::invalid_argument("Enter valid text (1\xe2\x80\x93" "100 UTF-8 bytes)");
        }
        trimmed_out.clear();
        return;
    }
    const wattwise::Appliance probe(1, t, "Validation", 1.0, 1, 0.0);
    trimmed_out = probe.name();
}

wattwise::DatasetClass parse_dataset_class(const std::string& s) {
    if (s == "synthetic") return wattwise::DatasetClass::synthetic;
    if (s == "household") return wattwise::DatasetClass::household;
    throw std::invalid_argument("Invalid dataset classification");
}

std::unique_ptr<wattwise::Tariff> build_tariff(const JsonValue& t) {
    if (t.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid tariff object");
    const std::string mode = extract_string(t.require("mode"));
    if (mode == "none") return nullptr;
    const double fixed = extract_number(t.require("fixed"));
    if (mode == "flat") {
        const double rate = extract_number(t.require("rate"));
        return std::make_unique<wattwise::FlatTariff>(rate, fixed);
    }
    if (mode == "progressive") {
        const JsonValue& slabs_v = t.require("slabs");
        if (slabs_v.type != JsonValue::Type::Array) throw std::invalid_argument("Invalid tariff slabs");
        std::vector<wattwise::TariffSlab> slabs;
        slabs.reserve(slabs_v.arr_val.size());
        for (const auto& sv : slabs_v.arr_val) {
            if (sv.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid slab entry");
            const JsonValue& upper_v = sv.require("upper");
            std::optional<double> upper;
            if (upper_v.type != JsonValue::Type::Null) {
                upper = extract_number(upper_v, 0.0, std::numeric_limits<double>::max(), false, true);
            }
            const double rate = extract_number(sv.require("rate"));
            slabs.push_back({upper, rate});
        }
        return std::make_unique<wattwise::ProgressiveTariff>(std::move(slabs), fixed);
    }
    throw std::invalid_argument("Unknown tariff");
}

struct ParsedApplianceInput {
    int external_id;
    std::string name;
    std::string category;
    double power;
    int quantity;
    double hours;
    std::string room;
    std::string model;
    std::optional<wattwise::ComparableReading> reference;
    std::optional<wattwise::ComparableReading> observation;
};

std::optional<wattwise::ComparableReading> parse_reading(const JsonValue* v) {
    if (!v || v->type == JsonValue::Type::Null) return std::nullopt;
    if (v->type != JsonValue::Type::Object) throw std::invalid_argument("Invalid measurement reading");
    const double kwh = extract_number(v->require("energy"));
    const int days = extract_int(v->require("days"), 1, 31);
    const int quantity = extract_int(v->require("quantity"), 1, wattwise::Appliance::max_quantity);
    const double hours = extract_number(v->require("hours"), 0.0, 24.0);
    std::string source;
    validate_optional_text(extract_string(v->require("source")), true, source);
    return wattwise::ComparableReading{kwh, days, quantity, hours, source};
}

ParsedApplianceInput parse_appliance_input(const JsonValue& v) {
    if (v.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid appliance object");
    const int id = extract_int(v.require("id"), 1, wattwise::Appliance::max_id);
    const std::string name_raw = extract_string(v.require("name"));
    const std::string cat_raw = extract_string(v.require("category"));
    const double power = extract_number(v.require("power"), 0.0, wattwise::Appliance::max_power, false, true);
    const int quantity = extract_int(v.require("quantity"), 1, wattwise::Appliance::max_quantity);
    const double hours = extract_number(v.require("hours"), 0.0, 24.0);
    const wattwise::Appliance validated(id, name_raw, cat_raw, power, quantity, hours);
    std::string room;
    if (const JsonValue* r = v.find("room"); r && r->type != JsonValue::Type::Null) {
        validate_optional_text(extract_string(*r), false, room);
    }
    std::string model;
    if (const JsonValue* m = v.find("model"); m && m->type != JsonValue::Type::Null) {
        validate_optional_text(extract_string(*m), false, model);
    }
    return ParsedApplianceInput{
        validated.id(),
        validated.name(),
        validated.category(),
        validated.power_w(),
        validated.quantity(),
        validated.daily_hours(),
        room,
        model,
        parse_reading(v.find("reference")),
        parse_reading(v.find("observation"))
    };
}

std::string serialize_reading(const std::optional<wattwise::ComparableReading>& r) {
    if (!r) return "null";
    std::ostringstream oss;
    oss << "{\"energy\":" << json_double(r->kwh)
        << ",\"days\":" << r->days
        << ",\"quantity\":" << r->quantity
        << ",\"hours\":" << json_double(r->hours)
        << ",\"source\":" << json_escape(r->source) << "}";
    return oss.str();
}

wattwise::History parse_history_array(const JsonValue& arr) {
    if (arr.type != JsonValue::Type::Array) throw std::invalid_argument("Expected history array");
    if (arr.arr_val.size() > wattwise::max_history) throw std::length_error("History capacity exceeded");
    wattwise::History out;
    out.reserve(arr.arr_val.size());
    for (const auto& item : arr.arr_val) {
        if (item.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid history record");
        out.push_back(wattwise::HistoryRecord{
            extract_string(item.require("granularity")),
            extract_string(item.require("period")),
            extract_string(item.require("source")),
            extract_number(item.require("kwh"))
        });
    }
    wattwise::validate_history(out);
    return out;
}

struct MappedCatalog {
    std::unique_ptr<wattwise::ApplianceCatalog> catalog;
    std::vector<int> ext_ids_by_internal_order;
    std::unordered_map<int, int> ext_to_int;
    std::unordered_map<int, int> int_to_ext;
    std::vector<ParsedApplianceInput> parsed_sorted;
};

MappedCatalog build_mapped_catalog(
    wattwise::DatasetClass classification,
    const JsonValue& arr,
    const JsonValue* overrides_obj = nullptr) {
    if (arr.type != JsonValue::Type::Array) throw std::invalid_argument("Expected appliances array");
    if (arr.arr_val.size() > wattwise::ApplianceCatalog::max_records) {
        throw std::length_error("Appliance capacity exceeded");
    }
    std::vector<ParsedApplianceInput> items;
    items.reserve(arr.arr_val.size());
    std::set<int> seen_ids;
    for (const auto& av : arr.arr_val) {
        ParsedApplianceInput p = parse_appliance_input(av);
        if (!seen_ids.insert(p.external_id).second) {
            throw std::invalid_argument("Duplicate appliance ID");
        }
        items.push_back(std::move(p));
    }
    std::sort(items.begin(), items.end(), [](const ParsedApplianceInput& a, const ParsedApplianceInput& b) {
        return a.external_id < b.external_id;
    });

    std::unordered_map<int, double> override_hours;
    if (overrides_obj && overrides_obj->type == JsonValue::Type::Object) {
        for (const auto& kv : overrides_obj->obj_val) {
            const int ext_id = extract_int(JsonValue{JsonValue::Type::String, false, 0.0, kv.first, {}, {}}, 1, wattwise::Appliance::max_id);
            const double h = extract_number(kv.second, 0.0, 24.0);
            override_hours[ext_id] = h;
        }
    }

    MappedCatalog mc;
    mc.catalog = std::make_unique<wattwise::ApplianceCatalog>(wattwise::DatasetContext{classification});
    for (const auto& item : items) {
        double h = item.hours;
        const auto ov = override_hours.find(item.external_id);
        if (ov != override_hours.end()) h = ov->second;
        const int internal_id = mc.catalog->add(item.name, item.category, item.power, item.quantity, h);
        mc.ext_to_int[item.external_id] = internal_id;
        mc.int_to_ext[internal_id] = item.external_id;
        mc.ext_ids_by_internal_order.push_back(item.external_id);
    }
    mc.parsed_sorted = std::move(items);
    return mc;
}

std::string build_stats_json() {
    std::ostringstream oss;
    oss << "{\"ok\":true,\"version\":\"2.0.0-rc2\",\"abi\":2"
        << ",\"cppStandard\":\"C++17\""
        << ",\"sizeofLongDouble\":" << sizeof(long double)
        << ",\"callCount\":" << g_call_count
        << ",\"activeAllocations\":" << g_active_allocs
        << ",\"operationCounts\":{";
    bool first = true;
    for (const auto& kv : g_op_counts) {
        if (!first) oss << ',';
        first = false;
        oss << json_escape(kv.first) << ':' << kv.second;
    }
    oss << "}}";
    return oss.str();
}

std::string dispatch_op(const std::string& op, const JsonValue& req) {
    if (op == "ping") {
        std::ostringstream oss;
        oss << "{\"ok\":true,\"engine\":\"C++17 / WebAssembly\",\"version\":\"2.0.0-rc2\",\"abi\":2"
            << ",\"sizeofLongDouble\":" << sizeof(long double)
            << ",\"callCount\":" << g_call_count
            << ",\"activeAllocations\":" << g_active_allocs
            << ",\"capabilities\":["
            << "\"parse_number\",\"estimate_consumption\",\"validate_appliance\","
            << "\"analyze_household\",\"billing\",\"tariff_curve\",\"compare_efficiency\","
            << "\"reconcile_household\",\"compare_energy\",\"assess_appliance\","
            << "\"validate_period\",\"previous_period\",\"validate_history\",\"history_series\","
            << "\"forecast\",\"backtest\",\"evaluate_predictions\",\"scenario_compare\","
            << "\"project_savings\",\"validate_profile\",\"stats\""
            << "]}";
        return oss.str();
    }

    if (op == "stats") {
        return build_stats_json();
    }

    if (op == "parse_number") {
        const double min_v = req.find("min") ? extract_number(*req.find("min"), -std::numeric_limits<double>::max(), std::numeric_limits<double>::max()) : 0.0;
        const double max_v = req.find("max") ? extract_number(*req.find("max"), -std::numeric_limits<double>::max(), std::numeric_limits<double>::max()) : std::numeric_limits<double>::max();
        const bool is_int = req.find("integer") ? extract_bool(*req.find("integer")) : false;
        const bool excl = req.find("exclusive") ? extract_bool(*req.find("exclusive")) : false;
        const JsonValue& text_v = req.require("text");
        const double val = extract_number(text_v, min_v, max_v, is_int, excl);
        return "{\"ok\":true,\"value\":" + json_double(val) + "}";
    }

    if (op == "estimate_consumption") {
        const double power = extract_number(req.require("power"), 0.0, wattwise::Appliance::max_power, false, true);
        const int qty = extract_int(req.require("quantity"), 1, wattwise::Appliance::max_quantity);
        const double hours = extract_number(req.require("hours"), 0.0, 24.0);
        const int days = extract_int(req.require("days"), 1, 366);
        const double kwh = finite_or_throw(wattwise::estimate_consumption(power, qty, hours, days));
        return "{\"ok\":true,\"kwh\":" + json_double(kwh) + "}";
    }

    if (op == "validate_appliance") {
        const ParsedApplianceInput p = parse_appliance_input(req.require("appliance"));
        std::ostringstream oss;
        oss << "{\"ok\":true,\"appliance\":{"
            << "\"id\":" << p.external_id
            << ",\"name\":" << json_escape(p.name)
            << ",\"category\":" << json_escape(p.category)
            << ",\"power\":" << json_double(p.power)
            << ",\"quantity\":" << p.quantity
            << ",\"hours\":" << json_double(p.hours)
            << ",\"room\":" << json_escape(p.room)
            << ",\"model\":" << json_escape(p.model)
            << ",\"reference\":" << serialize_reading(p.reference)
            << ",\"observation\":" << serialize_reading(p.observation)
            << "}}";
        return oss.str();
    }

    if (op == "analyze_household") {
        const int days = extract_int(req.require("days"), 1, 31);
        const wattwise::DatasetClass cls = req.find("classification")
            ? parse_dataset_class(extract_string(*req.find("classification")))
            : wattwise::DatasetClass::household;
        const JsonValue* ov = req.find("overrides");
        const MappedCatalog mc = build_mapped_catalog(cls, req.require("appliances"), ov);
        const wattwise::Analysis res = wattwise::analyze(*mc.catalog, days);

        // Map parsed metadata by internal ID so we preserve room/model/reference/observation on returned rows.
        std::unordered_map<int, const ParsedApplianceInput*> meta_by_ext;
        for (const auto& item : mc.parsed_sorted) meta_by_ext[item.external_id] = &item;

        std::ostringstream oss;
        oss << "{\"ok\":true,\"days\":" << res.total.days
            << ",\"total\":" << json_double(res.total.kwh)
            << ",\"rows\":[";
        for (std::size_t i = 0; i < res.appliances.size(); ++i) {
            if (i) oss << ',';
            const auto& row = res.appliances[i];
            const int ext_id = mc.int_to_ext.at(row.id);
            const auto* orig = meta_by_ext.at(ext_id);
            const auto* app_ptr = mc.catalog->find(row.id);
            const double daily_kwh = finite_or_throw(wattwise::EnergyCalculator::daily(*app_ptr));
            oss << "{\"id\":" << ext_id
                << ",\"name\":" << json_escape(row.name)
                << ",\"category\":" << json_escape(row.category)
                << ",\"power\":" << json_double(app_ptr->power_w())
                << ",\"quantity\":" << app_ptr->quantity()
                << ",\"hours\":" << json_double(app_ptr->daily_hours())
                << ",\"room\":" << json_escape(orig->room)
                << ",\"model\":" << json_escape(orig->model)
                << ",\"dailyKwh\":" << json_double(daily_kwh)
                << ",\"kwh\":" << json_double(row.kwh)
                << ",\"share\":" << json_opt_double(row.percent)
                << "}";
        }
        oss << "],\"categories\":[";
        for (std::size_t i = 0; i < res.categories.size(); ++i) {
            if (i) oss << ',';
            const auto& cat = res.categories[i];
            oss << "{\"name\":" << json_escape(cat.category)
                << ",\"kwh\":" << json_double(cat.kwh)
                << ",\"share\":" << json_opt_double(cat.percent)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "billing") {
        const auto tariff = build_tariff(req.require("tariff"));
        const double kwh = extract_number(req.require("energy"));
        const wattwise::TariffBreakdown b = wattwise::itemize_bill(tariff.get(), kwh);
        std::ostringstream oss;
        oss << "{\"ok\":true,\"total\":" << json_opt_double(b.total)
            << ",\"fixed\":" << json_double(b.fixed)
            << ",\"items\":[";
        for (std::size_t i = 0; i < b.items.size(); ++i) {
            if (i) oss << ',';
            const auto& item = b.items[i];
            oss << "{\"range\":" << json_escape(item.range)
                << ",\"lower\":" << json_double(item.lower)
                << ",\"upper\":" << json_opt_double(item.upper)
                << ",\"used\":" << json_double(item.used)
                << ",\"rate\":" << json_double(item.rate)
                << ",\"cost\":" << json_double(item.cost)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "tariff_curve") {
        const auto tariff = build_tariff(req.require("tariff"));
        const double selected = extract_number(req.require("selected"));
        if (!tariff) {
            return "{\"ok\":true,\"end\":0,\"points\":[]}";
        }
        const double end = std::max(300.0, std::min(1000000.0, selected * 1.5));
        std::vector<double> xs{0.0, end};
        for (int i = 0; i <= 20; ++i) {
            xs.push_back(end * static_cast<double>(i) / 20.0);
        }
        if (const auto* prog = dynamic_cast<const wattwise::ProgressiveTariff*>(tariff.get())) {
            for (const auto& slab : prog->slabs()) {
                if (slab.upper && *slab.upper > 0.0 && *slab.upper < end) {
                    xs.push_back(*slab.upper);
                }
            }
        }
        if (selected <= end) {
            xs.push_back(selected);
        }
        std::sort(xs.begin(), xs.end());
        xs.erase(std::unique(xs.begin(), xs.end()), xs.end());

        std::ostringstream oss;
        oss << "{\"ok\":true,\"end\":" << json_double(end) << ",\"points\":[";
        for (std::size_t i = 0; i < xs.size(); ++i) {
            if (i) oss << ',';
            const double cost = finite_or_throw(tariff->cost(xs[i]), "Bill arithmetic overflow");
            oss << "{\"energy\":" << json_double(xs[i])
                << ",\"cost\":" << json_double(cost) << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "compare_efficiency") {
        const JsonValue& av = req.require("appliance");
        const double power = extract_number(av.require("power"), 0.0, wattwise::Appliance::max_power, false, true);
        const int qty = extract_int(av.require("quantity"), 1, wattwise::Appliance::max_quantity);
        const double hours = extract_number(av.require("hours"), 0.0, 24.0);
        const wattwise::Appliance app(1, "Appliance", "Efficiency", power, qty, hours);
        const double alt_power = extract_number(req.require("alternativePower"), 0.0, wattwise::Appliance::max_power, false, true);
        const int days = extract_int(req.require("days"), 1, 366);
        const double household_kwh = extract_number(req.require("householdKwh"));
        const auto tariff = build_tariff(req.require("tariff"));
        const bool comparable = extract_bool(req.require("comparable"));
        const wattwise::EfficiencyComparison r = wattwise::compare_efficiency(
            app, alt_power, days, household_kwh, tariff.get(), comparable);
        std::ostringstream oss;
        oss << "{\"ok\":true"
            << ",\"baseline\":" << json_double(r.baseline)
            << ",\"alternative\":" << json_double(r.alternative)
            << ",\"saved\":" << json_double(r.saved)
            << ",\"reduction\":" << json_opt_double(r.reduction_percent)
            << ",\"before\":" << json_opt_double(r.baseline_bill)
            << ",\"after\":" << json_opt_double(r.revised_bill)
            << ",\"financial\":" << json_opt_double(r.financial_savings)
            << "}";
        return oss.str();
    }

    if (op == "reconcile_household") {
        const double estimated = extract_number(req.require("estimated"));
        const double reported = extract_number(req.require("reported"));
        const int days = extract_int(req.require("days"), 1, 366);
        const wattwise::HouseholdReconciliation r = wattwise::reconcile_household(estimated, reported, days);
        std::ostringstream oss;
        oss << "{\"ok\":true"
            << ",\"estimated\":" << json_double(r.estimated)
            << ",\"reported\":" << json_double(r.reported)
            << ",\"difference\":" << json_double(r.difference)
            << ",\"absolute\":" << json_double(r.absolute_difference)
            << ",\"deviation\":" << json_opt_double(r.deviation_percent)
            << "}";
        return oss.str();
    }

    if (op == "compare_energy") {
        const double expected = extract_number(req.require("expected"));
        const double observed = extract_number(req.require("observed"));
        const double low = req.find("low") ? extract_number(*req.find("low")) : 10.0;
        const double high = req.find("high") ? extract_number(*req.find("high"), low, std::numeric_limits<double>::max(), false, true) : 25.0;
        const wattwise::Comparison r = wattwise::compare_energy(expected, observed, low, high);
        std::ostringstream oss;
        oss << "{\"ok\":true"
            << ",\"difference\":" << json_opt_double(r.difference)
            << ",\"deviation\":" << json_opt_double(r.deviation)
            << ",\"status\":" << json_escape(wattwise::screening_label(r.screening))
            << "}";
        return oss.str();
    }

    if (op == "assess_appliance") {
        const ParsedApplianceInput p = parse_appliance_input(req.require("appliance"));
        const int days = extract_int(req.require("days"), 1, 31);
        const double low = req.find("low") ? extract_number(*req.find("low")) : 10.0;
        const double high = req.find("high") ? extract_number(*req.find("high"), low, std::numeric_limits<double>::max(), false, true) : 25.0;
        const wattwise::Appliance app(p.external_id, p.name, p.category, p.power, p.quantity, p.hours);
        const wattwise::Comparison r = wattwise::assess_appliance(app, days, p.reference, p.observation, low, high);
        const std::optional<double> ref_kwh = r.documented_reference ? r.expected : std::nullopt;
        const char* basis = r.documented_reference ? "Documented reference (user supplied)" : "Rated-power estimate";
        std::ostringstream oss;
        oss << "{\"ok\":true"
            << ",\"estimated\":" << json_double(r.rated_estimate)
            << ",\"expected\":" << json_opt_double(r.expected)
            << ",\"observed\":" << json_opt_double(r.observed)
            << ",\"reference\":" << json_opt_double(ref_kwh)
            << ",\"basis\":" << json_escape(basis)
            << ",\"difference\":" << json_opt_double(r.difference)
            << ",\"deviation\":" << json_opt_double(r.deviation)
            << ",\"status\":" << json_escape(wattwise::screening_label(r.screening))
            << "}";
        return oss.str();
    }

    if (op == "validate_period") {
        const std::string g = extract_string(req.require("granularity"));
        const std::string p = extract_string(req.require("period"));
        if (g == "daily") {
            wattwise::validate_date(p);
        } else if (g == "monthly") {
            (void)wattwise::preceding_period("monthly", p);
        } else {
            throw std::invalid_argument("Invalid granularity");
        }
        return "{\"ok\":true,\"period\":" + json_escape(p) + "}";
    }

    if (op == "previous_period") {
        const std::string g = extract_string(req.require("granularity"));
        const std::string p = extract_string(req.require("period"));
        const std::string prev = wattwise::preceding_period(g, p);
        return "{\"ok\":true,\"period\":" + json_escape(prev) + "}";
    }

    if (op == "validate_history") {
        const wattwise::History hist = parse_history_array(req.require("rows"));
        std::ostringstream oss;
        oss << "{\"ok\":true,\"rows\":[";
        for (std::size_t i = 0; i < hist.size(); ++i) {
            if (i) oss << ',';
            oss << "{\"granularity\":" << json_escape(hist[i].granularity)
                << ",\"period\":" << json_escape(hist[i].period)
                << ",\"source\":" << json_escape(hist[i].source)
                << ",\"kwh\":" << json_double(hist[i].kwh)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "history_series") {
        const wattwise::History hist = parse_history_array(req.require("rows"));
        const std::string g = extract_string(req.require("granularity"));
        const std::string src = extract_string(req.require("source"));
        const std::string as_of = extract_string(req.require("asOf"));
        wattwise::validate_date(as_of);
        if (g != "daily" && g != "monthly") throw std::invalid_argument("Invalid granularity");
        if (src != "user_entered_estimate" && src != "user_reported_meter_derived") {
            throw std::invalid_argument("Invalid history source");
        }
        const std::string cutoff = as_of.substr(0, g == "monthly" ? 7U : 10U);
        std::ostringstream oss;
        oss << "{\"ok\":true,\"rows\":[";
        bool first = true;
        for (const auto& r : hist) {
            if (r.granularity == g && r.source == src && r.period < cutoff) {
                if (!first) oss << ',';
                first = false;
                oss << "{\"granularity\":" << json_escape(r.granularity)
                    << ",\"period\":" << json_escape(r.period)
                    << ",\"source\":" << json_escape(r.source)
                    << ",\"kwh\":" << json_double(r.kwh)
                    << "}";
            }
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "forecast") {
        const wattwise::History hist = parse_history_array(req.require("rows"));
        const std::string g = extract_string(req.require("granularity"));
        const std::string src = extract_string(req.require("source"));
        const std::string as_of = extract_string(req.require("asOf"));
        const int max_w = (g == "daily") ? 365 : 120;
        const int window = extract_int(req.require("window"), 1, max_w);
        const wattwise::DatasetClass cls = req.find("classification")
            ? parse_dataset_class(extract_string(*req.find("classification")))
            : wattwise::DatasetClass::synthetic;
        const std::string id = req.find("datasetId") ? extract_string(*req.find("datasetId")) : std::string(32, '0');
        const wattwise::Metadata meta{id, cls, 0};
        const wattwise::Forecast f = wattwise::forecast(meta, hist, g, src, as_of, window);
        std::ostringstream oss;
        oss << "{\"ok\":true,\"target\":" << json_escape(f.target)
            << ",\"kwh\":" << json_double(f.kwh)
            << ",\"used\":[";
        for (std::size_t i = 0; i < f.used.size(); ++i) {
            if (i) oss << ',';
            oss << "{\"granularity\":" << json_escape(f.used[i].granularity)
                << ",\"period\":" << json_escape(f.used[i].period)
                << ",\"source\":" << json_escape(f.used[i].source)
                << ",\"kwh\":" << json_double(f.used[i].kwh)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "backtest") {
        const wattwise::History hist = parse_history_array(req.require("rows"));
        const std::string g = extract_string(req.require("granularity"));
        const std::string src = extract_string(req.require("source"));
        const std::string as_of = extract_string(req.require("asOf"));
        const int max_w = (g == "daily") ? 365 : 120;
        const int window = extract_int(req.require("window"), 1, max_w);
        const wattwise::ForecastEvaluation ev = wattwise::backtest(hist, g, src, as_of, window);
        std::ostringstream oss;
        oss << "{\"ok\":true,\"mae\":" << json_double(ev.mae)
            << ",\"rmse\":" << json_double(ev.rmse)
            << ",\"mape\":" << json_opt_double(ev.mape)
            << ",\"excluded\":" << ev.excluded_zero
            << ",\"gaps\":" << ev.skipped_gaps
            << ",\"rows\":[";
        for (std::size_t i = 0; i < ev.points.size(); ++i) {
            if (i) oss << ',';
            const auto& pt = ev.points[i];
            oss << "{\"period\":" << json_escape(pt.period)
                << ",\"actual\":" << json_double(pt.actual)
                << ",\"predicted\":" << json_double(pt.predicted)
                << ",\"error\":" << json_double(pt.absolute_error)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "evaluate_predictions") {
        const JsonValue& pts_v = req.require("points");
        if (pts_v.type != JsonValue::Type::Array) throw std::invalid_argument("Expected points array");
        const int window = req.find("window") ? extract_int(*req.find("window"), 1, 365) : 1;
        std::vector<wattwise::EvaluationPoint> pts;
        pts.reserve(pts_v.arr_val.size());
        for (const auto& pv : pts_v.arr_val) {
            if (pv.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid evaluation point");
            const std::string period = pv.find("period") ? extract_string(*pv.find("period")) : "";
            pts.push_back(wattwise::EvaluationPoint{
                period,
                extract_number(pv.require("actual")),
                extract_number(pv.require("predicted")),
                0.0
            });
        }
        const wattwise::ForecastEvaluation ev = wattwise::evaluate_predictions(pts, window);
        std::ostringstream oss;
        oss << "{\"ok\":true,\"mae\":" << json_double(ev.mae)
            << ",\"rmse\":" << json_double(ev.rmse)
            << ",\"mape\":" << json_opt_double(ev.mape)
            << ",\"excluded\":" << ev.excluded_zero
            << ",\"rows\":[";
        for (std::size_t i = 0; i < ev.points.size(); ++i) {
            if (i) oss << ',';
            const auto& pt = ev.points[i];
            oss << "{\"period\":" << json_escape(pt.period)
                << ",\"actual\":" << json_double(pt.actual)
                << ",\"predicted\":" << json_double(pt.predicted)
                << ",\"error\":" << json_double(pt.absolute_error)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "scenario_compare") {
        const int days = extract_int(req.require("days"), 1, 31);
        const wattwise::DatasetClass cls = req.find("classification")
            ? parse_dataset_class(extract_string(*req.find("classification")))
            : wattwise::DatasetClass::household;
        const std::string dataset_id = req.find("datasetId") ? extract_string(*req.find("datasetId")) : std::string(32, '0');
        const MappedCatalog mc = build_mapped_catalog(cls, req.require("appliances"));

        const JsonValue& ov_v = req.require("overrides");
        if (ov_v.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid overrides object");
        std::vector<wattwise::Override> overrides;
        overrides.reserve(ov_v.obj_val.size());
        for (const auto& kv : ov_v.obj_val) {
            const int ext_id = extract_int(JsonValue{JsonValue::Type::String, false, 0.0, kv.first, {}, {}}, 1, wattwise::Appliance::max_id);
            const auto it = mc.ext_to_int.find(ext_id);
            if (it == mc.ext_to_int.end()) throw std::invalid_argument("Unknown appliance");
            const double h = extract_number(kv.second, 0.0, 24.0);
            overrides.push_back({it->second, h});
        }

        const auto tariff = build_tariff(req.require("tariff"));
        const wattwise::Metadata meta{dataset_id, cls, static_cast<int>(mc.catalog->high_water())};
        const wattwise::Scenario sc = wattwise::compare(meta, *mc.catalog, days, overrides, tariff.get());
        const wattwise::Analysis base_analysis = wattwise::analyze(*mc.catalog, days);

        // Compute revised analysis for revised category breakdown if needed.
        std::ostringstream oss;
        oss << "{\"ok\":true"
            << ",\"days\":" << sc.days
            << ",\"base\":{\"total\":" << json_double(sc.original) << "}"
            << ",\"revised\":{\"total\":" << json_double(sc.revised) << "}"
            << ",\"saved\":" << json_double(sc.saved)
            << ",\"reduction\":" << json_opt_double(sc.reduction)
            << ",\"bill\":" << json_opt_double(sc.billing ? std::optional<double>(sc.billing->original) : std::nullopt)
            << ",\"newBill\":" << json_opt_double(sc.billing ? std::optional<double>(sc.billing->revised) : std::nullopt)
            << ",\"cost\":" << json_opt_double(sc.billing ? std::optional<double>(sc.billing->saved) : std::nullopt)
            << ",\"baseCategories\":[";
        for (std::size_t i = 0; i < base_analysis.categories.size(); ++i) {
            if (i) oss << ',';
            oss << "{\"name\":" << json_escape(base_analysis.categories[i].category)
                << ",\"kwh\":" << json_double(base_analysis.categories[i].kwh)
                << ",\"share\":" << json_opt_double(base_analysis.categories[i].percent) << "}";
        }
        oss << "],\"rows\":[";
        for (std::size_t i = 0; i < sc.rows.size(); ++i) {
            if (i) oss << ',';
            const auto& r = sc.rows[i];
            const int ext_id = mc.int_to_ext.at(r.id);
            const auto* app_ptr = mc.catalog->find(r.id);
            const double row_saved = finite_or_throw(r.original_kwh - r.revised_kwh);
            oss << "{\"id\":" << ext_id
                << ",\"name\":" << json_escape(r.name)
                << ",\"category\":" << json_escape(app_ptr->category())
                << ",\"power\":" << json_double(app_ptr->power_w())
                << ",\"quantity\":" << app_ptr->quantity()
                << ",\"hours\":" << json_double(r.original_hours)
                << ",\"newHours\":" << json_double(r.revised_hours)
                << ",\"originalKwh\":" << json_double(r.original_kwh)
                << ",\"revisedKwh\":" << json_double(r.revised_kwh)
                << ",\"saved\":" << json_double(row_saved)
                << "}";
        }
        oss << "]}";
        return oss.str();
    }

    if (op == "project_savings") {
        const JsonValue& sv = req.require("scenario");
        const int days = extract_int(req.require("days"), 1, 31);
        const bool rep_month = extract_bool(req.require("representativeMonth"));
        const JsonValue& fv = req.require("factor");
        std::optional<double> factor;
        if (fv.type != JsonValue::Type::Null) {
            factor = extract_number(fv);
        }
        wattwise::Scenario sc;
        sc.days = days;
        sc.original = extract_number(sv.require("original"));
        sc.revised = extract_number(sv.require("revised"));
        sc.saved = sc.original - sc.revised;
        if (const JsonValue* bill_v = sv.find("bill"); bill_v && bill_v->type != JsonValue::Type::Null) {
            const double orig_b = extract_number(*bill_v);
            const double rev_b = extract_number(sv.require("newBill"));
            sc.billing = wattwise::ScenarioBilling{orig_b, rev_b, orig_b - rev_b};
        }
        const wattwise::Projection p = wattwise::project_savings(sc, rep_month, factor);
        std::ostringstream oss;
        oss << "{\"ok\":true"
            << ",\"annualEnergy\":" << json_opt_double(p.annual_energy)
            << ",\"annualCost\":" << json_opt_double(p.annual_cost)
            << ",\"emissions\":" << json_opt_double(p.baseline_emissions)
            << ",\"revisedEmissions\":" << json_opt_double(p.revised_emissions)
            << ",\"savedEmissions\":" << json_opt_double(p.saved_emissions)
            << "}";
        return oss.str();
    }

    if (op == "validate_profile") {
        const JsonValue& p = req.require("profile");
        if (p.type != JsonValue::Type::Object) throw std::invalid_argument("Invalid household profile");
        const std::string id = extract_string(p.require("id"));
        if (id.size() != 32U) throw std::invalid_argument("Invalid household profile");
        for (char c : id) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
                throw std::invalid_argument("Invalid household profile");
            }
        }
        const wattwise::DatasetClass cls = parse_dataset_class(extract_string(p.require("classification")));
        const int high_water = extract_int(p.require("highWater"), 0, wattwise::Appliance::max_id);
        const MappedCatalog mc = build_mapped_catalog(cls, p.require("appliances"));
        for (const auto& item : mc.parsed_sorted) {
            if (item.external_id > high_water) {
                throw std::invalid_argument("Duplicate or unreserved ID");
            }
        }
        const auto tariff = build_tariff(p.require("tariff"));
        (void)wattwise::estimate_bill(tariff.get(), 0.0);
        const double max31 = wattwise::EnergyCalculator::household_period(*mc.catalog, 31).kwh;
        (void)wattwise::estimate_bill(tariff.get(), max31);
        const wattwise::History hist = p.find("history") ? parse_history_array(*p.find("history")) : wattwise::History{};
        std::string label;
        const std::string raw_label = p.find("label") ? extract_string(*p.find("label")) : std::string("My home");
        validate_optional_text(raw_label, true, label);

        // Preserve original appliance input order by building lookup map.
        std::unordered_map<int, const ParsedApplianceInput*> by_id;
        for (const auto& item : mc.parsed_sorted) by_id[item.external_id] = &item;

        std::ostringstream oss;
        oss << "{\"ok\":true,\"profile\":{"
            << "\"id\":" << json_escape(id)
            << ",\"classification\":" << json_escape(wattwise::DatasetContext(cls).label())
            << ",\"highWater\":" << high_water
            << ",\"label\":" << json_escape(label)
            << ",\"appliances\":[";
        const auto& arr = p.require("appliances").arr_val;
        for (std::size_t i = 0; i < arr.size(); ++i) {
            if (i) oss << ',';
            const int ext_id = extract_int(arr[i].require("id"), 1, wattwise::Appliance::max_id);
            const auto* item = by_id.at(ext_id);
            oss << "{\"id\":" << item->external_id
                << ",\"name\":" << json_escape(item->name)
                << ",\"category\":" << json_escape(item->category)
                << ",\"power\":" << json_double(item->power)
                << ",\"quantity\":" << item->quantity
                << ",\"hours\":" << json_double(item->hours)
                << ",\"room\":" << json_escape(item->room)
                << ",\"model\":" << json_escape(item->model)
                << ",\"reference\":" << serialize_reading(item->reference)
                << ",\"observation\":" << serialize_reading(item->observation)
                << "}";
        }
        oss << "],\"tariff\":";
        if (!tariff) {
            oss << "{\"mode\":\"none\"}";
        } else if (const auto* f = dynamic_cast<const wattwise::FlatTariff*>(tariff.get())) {
            oss << "{\"mode\":\"flat\",\"fixed\":" << json_double(f->fixed())
                << ",\"rate\":" << json_double(f->rate()) << "}";
        } else if (const auto* pt = dynamic_cast<const wattwise::ProgressiveTariff*>(tariff.get())) {
            oss << "{\"mode\":\"progressive\",\"fixed\":" << json_double(pt->fixed()) << ",\"slabs\":[";
            const auto& slabs = pt->slabs();
            for (std::size_t i = 0; i < slabs.size(); ++i) {
                if (i) oss << ',';
                oss << "{\"upper\":" << json_opt_double(slabs[i].upper)
                    << ",\"rate\":" << json_double(slabs[i].rate) << "}";
            }
            oss << "]}";
        }
        oss << ",\"history\":[";
        for (std::size_t i = 0; i < hist.size(); ++i) {
            if (i) oss << ',';
            oss << "{\"granularity\":" << json_escape(hist[i].granularity)
                << ",\"period\":" << json_escape(hist[i].period)
                << ",\"source\":" << json_escape(hist[i].source)
                << ",\"kwh\":" << json_double(hist[i].kwh)
                << "}";
        }
        oss << "]}}";
        return oss.str();
    }

    throw std::invalid_argument("Unknown WASM operation: " + op);
}

int write_response(const std::string& json, std::uint8_t** out_ptr, std::uint32_t* out_len, int code) noexcept {
    if (json.size() > kMaxPayloadBytes) return 5;
    std::uint8_t* buf = ww_wasm_alloc(json.size());
    if (!buf) return 5;
    if (!json.empty()) {
        std::memcpy(buf, json.data(), json.size());
    }
    *out_ptr = buf;
    *out_len = static_cast<std::uint32_t>(json.size());
    return code;
}

}  // namespace

extern "C" {

WW_WASM_EXPORT int ww_wasm_api_version() noexcept {
    return 2;
}

WW_WASM_EXPORT const char* ww_wasm_engine_info() noexcept {
    static const char* kInfo =
        "{\"engine\":\"C++17 / WebAssembly\",\"version\":\"2.0.0-rc2\",\"abi\":2,"
        "\"cppStandard\":\"C++17\"}";
    return kInfo;
}

WW_WASM_EXPORT std::uint8_t* ww_wasm_alloc(std::size_t bytes) noexcept {
    if (bytes > kMaxPayloadBytes) return nullptr;
    void* p = std::malloc(bytes == 0U ? 1U : bytes);
    if (!p) return nullptr;
    ++g_active_allocs;
    return static_cast<std::uint8_t*>(p);
}

WW_WASM_EXPORT void ww_wasm_free(std::uint8_t* ptr) noexcept {
    if (!ptr) return;
    if (g_active_allocs > 0U) {
        --g_active_allocs;
    }
    std::free(ptr);
}

WW_WASM_EXPORT std::uint64_t ww_wasm_call_count() noexcept {
    return g_call_count;
}

WW_WASM_EXPORT std::uint64_t ww_wasm_active_allocations() noexcept {
    return g_active_allocs;
}

WW_WASM_EXPORT int ww_wasm_invoke(
    const char* op_ptr,
    std::size_t op_len,
    const char* req_ptr,
    std::size_t req_len,
    std::uint8_t** out_ptr,
    std::uint32_t* out_len) noexcept {
    if (!op_ptr || op_len == 0U || op_len > 128U || !out_ptr || !out_len) {
        return 5;
    }
    if (req_len > kMaxPayloadBytes || (req_len > 0U && !req_ptr)) {
        return 5;
    }
    *out_ptr = nullptr;
    *out_len = 0U;

    const std::string op(op_ptr, op_len);
    ++g_call_count;
    ++g_op_counts[op];

    try {
        const JsonValue req = (req_len == 0U)
            ? JsonValue{JsonValue::Type::Object, false, 0.0, "", {}, {}}
            : JsonParser(req_ptr, req_len).parse();
        const std::string resp = dispatch_op(op, req);
        return write_response(resp, out_ptr, out_len, 0);
    } catch (const std::invalid_argument& ex) {
        return write_response(
            "{\"ok\":false,\"code\":1,\"errorType\":\"invalid_argument\",\"error\":" + json_escape(ex.what()) + "}",
            out_ptr, out_len, 1);
    } catch (const std::overflow_error& ex) {
        return write_response(
            "{\"ok\":false,\"code\":2,\"errorType\":\"overflow_error\",\"error\":" + json_escape(ex.what()) + "}",
            out_ptr, out_len, 2);
    } catch (const std::length_error& ex) {
        return write_response(
            "{\"ok\":false,\"code\":3,\"errorType\":\"length_error\",\"error\":" + json_escape(ex.what()) + "}",
            out_ptr, out_len, 3);
    } catch (const std::exception& ex) {
        return write_response(
            "{\"ok\":false,\"code\":4,\"errorType\":\"runtime_error\",\"error\":" + json_escape(ex.what()) + "}",
            out_ptr, out_len, 4);
    } catch (...) {
        return write_response(
            "{\"ok\":false,\"code\":4,\"errorType\":\"unknown_error\",\"error\":\"Unknown C++ exception\"}",
            out_ptr, out_len, 4);
    }
}

}  // extern "C"
