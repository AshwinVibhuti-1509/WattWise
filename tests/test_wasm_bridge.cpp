#include "wattwise/wasm_bridge.hpp"
#include "wattwise/tariff_breakdown.hpp"
#include "wattwise/analytics.hpp"
#include "wattwise/consumption_comparison.hpp"
#include "wattwise/consumption_estimator.hpp"
#include "wattwise/forecast.hpp"
#include "wattwise/forecast_evaluation.hpp"
#include "wattwise/scenario.hpp"
#include "wattwise/sustainability.hpp"
#include <cmath>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>

namespace {

struct CallResult {
    int code;
    std::string body;
};

CallResult invoke_bridge(const std::string& op, const std::string& req) {
    const std::size_t op_len = op.size();
    const std::size_t req_len = req.size();
    std::uint8_t* op_buf = ww_wasm_alloc(op_len);
    std::uint8_t* req_buf = ww_wasm_alloc(req_len);
    if (!op_buf || !req_buf) {
        ww_wasm_free(op_buf);
        ww_wasm_free(req_buf);
        return {5, ""};
    }
    if (op_len > 0) std::memcpy(op_buf, op.data(), op_len);
    if (req_len > 0) std::memcpy(req_buf, req.data(), req_len);
    std::uint8_t* out_ptr = nullptr;
    std::uint32_t out_len = 0;
    const int rc = ww_wasm_invoke(
        reinterpret_cast<const char*>(op_buf), op_len,
        reinterpret_cast<const char*>(req_buf), req_len,
        &out_ptr, &out_len);
    std::string body;
    if (out_ptr && out_len > 0) {
        body.assign(reinterpret_cast<const char*>(out_ptr), out_len);
    }
    ww_wasm_free(out_ptr);
    ww_wasm_free(req_buf);
    ww_wasm_free(op_buf);
    return {rc, body};
}

double extract_json_num(const std::string& body, const std::string& key) {
    const std::string needle = "\"" + key + "\":";
    const std::size_t pos = body.find(needle);
    if (pos == std::string::npos) return std::numeric_limits<double>::quiet_NaN();
    return std::stod(body.substr(pos + needle.size()));
}

bool near(double a, double b) {
    return std::isfinite(a) && std::abs(a - b) <= 1e-9;
}

}  // namespace

int main() {
    int passed = 0, failed = 0;
    const auto check = [&](bool ok, const char* label) {
        std::cout << (ok ? "PASS " : "FAIL ") << label << '\n';
        if (ok) ++passed; else ++failed;
    };

    check(ww_wasm_api_version() == 2, "ABI version is 2");
    check(std::string(ww_wasm_engine_info()).find("2.0.0-rc2") != std::string::npos, "engine info contains 2.0.0-rc2");
    check(ww_wasm_active_allocations() == 0, "initial active allocations is 0");

    {
        const auto r = invoke_bridge("ping", "{}");
        check(r.code == 0 && r.body.find("\"ok\":true") != std::string::npos && r.body.find("\"abi\":2") != std::string::npos, "ping returns ok and ABI v2");
    }

    // Bad ABI pointers rejected cleanly with code 5 and no leak.
    {
        std::uint8_t* out_p = nullptr;
        std::uint32_t out_l = 0;
        check(ww_wasm_invoke(nullptr, 4, "{}", 2, &out_p, &out_l) == 5, "null op pointer returns 5");
        check(ww_wasm_invoke("ping", 0, "{}", 2, &out_p, &out_l) == 5, "zero op len returns 5");
        check(ww_wasm_invoke("ping", 4, "{}", 2, nullptr, &out_l) == 5, "null out_ptr returns 5");
    }

    // Estimate consumption 1-366 days and lexical negative underflow.
    {
        const auto r1 = invoke_bridge("estimate_consumption", "{\"power\":75,\"quantity\":2,\"hours\":8,\"days\":30}");
        check(r1.code == 0 && r1.body.find("36") != std::string::npos, "estimate 75W x 2 x 8h x 30d = 36");
        const auto r2 = invoke_bridge("estimate_consumption", "{\"power\":75,\"quantity\":2,\"hours\":\"-1e-999\",\"days\":30}");
        check(r2.code == 1 && r2.body.find("\"errorType\":\"invalid_argument\"") != std::string::npos, "lexical negative underflow rejected with code 1");
        const auto r3 = invoke_bridge("estimate_consumption", "{\"power\":1000000,\"quantity\":1000,\"hours\":24,\"days\":366}");
        check(r3.code == 0 && r3.body.find("8784000000") != std::string::npos, "366-day max estimate");
    }

    // Parse number bounds, integers, signed zero.
    {
        check(invoke_bridge("parse_number", "{\"text\":\"-0.0\",\"min\":0}").code == 0, "parse_number accepts -0.0");
        check(invoke_bridge("parse_number", "{\"text\":\"1.5\",\"min\":0,\"integer\":true}").code == 1, "parse_number rejects non-integer");
        check(invoke_bridge("parse_number", "{\"text\":\"1e309\",\"min\":0}").code == 2, "parse_number overflow returns code 2");
        check(invoke_bridge("parse_number", "{\"text\":\"-1e-999\",\"min\":0}").code == 1, "parse_number rejects negative underflow");
    }

    // Household analysis with non-sequential external IDs and tie-breaking.
    {
        const std::string req =
            "{\"classification\":\"synthetic\",\"days\":30,\"appliances\":["
            "{\"id\":42,\"name\":\"Bulbs\",\"category\":\"Lighting\",\"power\":10,\"quantity\":4,\"hours\":6},"
            "{\"id\":7,\"name\":\"Fans\",\"category\":\"Cooling\",\"power\":75,\"quantity\":3,\"hours\":8},"
            "{\"id\":100,\"name\":\"Laptop\",\"category\":\"Electronics\",\"power\":65,\"quantity\":1,\"hours\":5},"
            "{\"id\":15,\"name\":\"Television\",\"category\":\"Electronics\",\"power\":100,\"quantity\":1,\"hours\":4},"
            "{\"id\":99,\"name\":\"Water heater\",\"category\":\"Heating\",\"power\":2000,\"quantity\":1,\"hours\":1}"
            "]}";
        const auto r = invoke_bridge("analyze_household", req);
        check(r.code == 0 && near(extract_json_num(r.body, "total"), 142.95) && r.body.find("\"id\":99") != std::string::npos, "analyze comprehensive household preserves external IDs");
        const std::string dup_req =
            "{\"classification\":\"household\",\"days\":30,\"appliances\":["
            "{\"id\":5,\"name\":\"A\",\"category\":\"Other\",\"power\":10,\"quantity\":1,\"hours\":1},"
            "{\"id\":5,\"name\":\"B\",\"category\":\"Other\",\"power\":10,\"quantity\":1,\"hours\":1}"
            "]}";
        check(invoke_bridge("analyze_household", dup_req).code == 1, "duplicate external ID rejected");
    }

    // Tariff billing & itemization.
    {
        const std::string prog =
            "{\"tariff\":{\"mode\":\"progressive\",\"fixed\":100,\"slabs\":[{\"upper\":100,\"rate\":4},{\"upper\":200,\"rate\":6},{\"upper\":null,\"rate\":8}]},\"energy\":142.95}";
        const auto r = invoke_bridge("billing", prog);
        check(r.code == 0 && near(extract_json_num(r.body, "total"), 757.70) && r.body.find("100\xe2\x80\x93" "200") != std::string::npos, "progressive bill 757.70 with itemized slabs");
        const auto ovf = invoke_bridge("billing", "{\"tariff\":{\"mode\":\"flat\",\"fixed\":0,\"rate\":2},\"energy\":1.7976931348623157e+308}");
        check(ovf.code == 2 && ovf.body.find("\"errorType\":\"overflow_error\"") != std::string::npos, "billing overflow propagates code 2");
        const auto none_t = invoke_bridge("billing", "{\"tariff\":{\"mode\":\"none\"},\"energy\":100}");
        check(none_t.code == 0 && none_t.body.find("\"total\":null") != std::string::npos, "unconfigured tariff returns total null");
        const auto zero_t = invoke_bridge("billing", "{\"tariff\":{\"mode\":\"flat\",\"fixed\":0,\"rate\":0},\"energy\":100}");
        check(zero_t.code == 0 && zero_t.body.find("\"total\":0") != std::string::npos, "configured zero tariff returns total 0");

        // Direct C++ tariff_breakdown unit check.
        wattwise::ProgressiveTariff pt({{100.0, 4.0}, {200.0, 6.0}, {std::nullopt, 8.0}}, 100.0);
        const auto bd = wattwise::itemize_bill(&pt, 142.95);
        check(bd.total && std::abs(*bd.total - 757.7) < 1e-9 && bd.items.size() == 3 && std::abs(bd.items[1].used - 42.95) < 1e-9, "itemize_bill matches ProgressiveTariff");
    }

    // Efficiency, reconciliation, anomaly screening.
    {
        const auto ef = invoke_bridge("compare_efficiency",
            "{\"appliance\":{\"power\":75,\"quantity\":2,\"hours\":8},\"alternativePower\":30,\"days\":30,\"householdKwh\":142.95,"
            "\"tariff\":{\"mode\":\"progressive\",\"fixed\":100,\"slabs\":[{\"upper\":100,\"rate\":4},{\"upper\":200,\"rate\":6},{\"upper\":null,\"rate\":8}]},\"comparable\":true}");
        check(ef.code == 0 && ef.body.find("21.6") != std::string::npos && ef.body.find("\"reduction\":60") != std::string::npos, "compare_efficiency 21.6 kWh / 60%");
        const auto rec = invoke_bridge("reconcile_household", "{\"estimated\":142.95,\"reported\":180,\"days\":30}");
        check(rec.code == 0 && rec.body.find("37.05") != std::string::npos, "reconcile_household 37.05");
        const auto cmp_ovf = invoke_bridge("compare_energy", "{\"expected\":1e-310,\"observed\":1}");
        check(cmp_ovf.code == 2, "compare_energy subnormal overflow returns code 2");
    }

    // Scenario + Sustainability + Forecast + Backtest.
    {
        const std::string sc_req =
            "{\"classification\":\"synthetic\",\"datasetId\":\"f9746de73a7374832543ca2802639d6d\",\"days\":30,"
            "\"appliances\":["
            "{\"id\":1,\"name\":\"LED bulbs\",\"category\":\"Lighting\",\"power\":10,\"quantity\":4,\"hours\":6},"
            "{\"id\":2,\"name\":\"Fans\",\"category\":\"Cooling\",\"power\":75,\"quantity\":3,\"hours\":8},"
            "{\"id\":3,\"name\":\"Laptop\",\"category\":\"Electronics\",\"power\":65,\"quantity\":1,\"hours\":5},"
            "{\"id\":4,\"name\":\"Television\",\"category\":\"Electronics\",\"power\":100,\"quantity\":1,\"hours\":4},"
            "{\"id\":5,\"name\":\"Water heater\",\"category\":\"Heating\",\"power\":2000,\"quantity\":1,\"hours\":1}"
            "],"
            "\"tariff\":{\"mode\":\"progressive\",\"fixed\":100,\"slabs\":[{\"upper\":100,\"rate\":4},{\"upper\":200,\"rate\":6},{\"upper\":null,\"rate\":8}]},"
            "\"overrides\":{\"2\":6,\"5\":0.5}}";
        const auto sc = invoke_bridge("scenario_compare", sc_req);
        check(sc.code == 0 && near(extract_json_num(sc.body, "saved"), 43.50) && near(extract_json_num(sc.body, "cost"), 259.90) && near(extract_json_num(sc.body, "newBill"), 497.80), "scenario_compare comprehensive fixture");

        const auto proj = invoke_bridge("project_savings",
            "{\"scenario\":{\"original\":142.95,\"revised\":99.45,\"bill\":757.7,\"newBill\":497.8},\"days\":30,\"representativeMonth\":true,\"factor\":0.5}");
        check(proj.code == 0 && near(extract_json_num(proj.body, "annualEnergy"), 522.0) && near(extract_json_num(proj.body, "annualCost"), 3118.80) && near(extract_json_num(proj.body, "savedEmissions"), 21.75), "project_savings 522 kWh / 3118.80 / 21.75 kgCO2e");

        const std::string hist =
            "[{\"granularity\":\"monthly\",\"period\":\"2026-09\",\"source\":\"user_entered_estimate\",\"kwh\":120},"
            "{\"granularity\":\"monthly\",\"period\":\"2026-10\",\"source\":\"user_entered_estimate\",\"kwh\":150},"
            "{\"granularity\":\"monthly\",\"period\":\"2026-11\",\"source\":\"user_entered_estimate\",\"kwh\":180}]";
        const auto fc = invoke_bridge("forecast", "{\"rows\":" + hist + ",\"granularity\":\"monthly\",\"source\":\"user_entered_estimate\",\"asOf\":\"2026-12-01\",\"window\":2}");
        check(fc.code == 0 && fc.body.find("165") != std::string::npos, "forecast window=2 -> 165");
        const auto bt = invoke_bridge("backtest", "{\"rows\":" + hist + ",\"granularity\":\"monthly\",\"source\":\"user_entered_estimate\",\"asOf\":\"2026-12-01\",\"window\":2}");
        check(bt.code == 0 && bt.body.find("\"mae\":45") != std::string::npos && bt.body.find("\"rmse\":45") != std::string::npos && bt.body.find("\"mape\":25") != std::string::npos, "backtest MAE=45 RMSE=45 MAPE=25");
    }

    // Repeated execution (1000 calls) + active allocations check.
    for (int i = 0; i < 1000; ++i) {
        const auto r = invoke_bridge("estimate_consumption", "{\"power\":75,\"quantity\":2,\"hours\":8,\"days\":30}");
        if (r.code != 0) {
            check(false, "1000 repeated calls");
            break;
        }
    }
    check(ww_wasm_active_allocations() == 0, "active allocations == 0 after 1000+ calls and errors");
    check(ww_wasm_call_count() >= 1015, "call count tracks all bridge invocations");

    std::cout << passed << '/' << (passed + failed) << " passed\n";
    return failed ? 1 : 0;
}
