#include "wattwise/wasm_bridge.hpp"
#include <cstring>
#include <iostream>
#include <string>

int main() {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty()) continue;
        const std::size_t tab = line.find('\t');
        if (tab == std::string::npos) {
            std::cout << "{\"code\":5,\"error\":\"bad input\"}\n";
            continue;
        }
        const std::string op = line.substr(0, tab);
        const std::string req = line.substr(tab + 1);
        std::uint8_t* op_buf = ww_wasm_alloc(op.size());
        std::uint8_t* req_buf = ww_wasm_alloc(req.size());
        if (!op_buf || !req_buf) {
            ww_wasm_free(op_buf);
            ww_wasm_free(req_buf);
            std::cout << "{\"code\":5,\"error\":\"alloc failed\"}\n";
            continue;
        }
        if (!op.empty()) std::memcpy(op_buf, op.data(), op.size());
        if (!req.empty()) std::memcpy(req_buf, req.data(), req.size());
        std::uint8_t* out_ptr = nullptr;
        std::uint32_t out_len = 0;
        const int rc = ww_wasm_invoke(
            reinterpret_cast<const char*>(op_buf), op.size(),
            reinterpret_cast<const char*>(req_buf), req.size(),
            &out_ptr, &out_len);
        std::string resp(out_ptr ? reinterpret_cast<const char*>(out_ptr) : "{}", out_ptr ? out_len : 2);
        ww_wasm_free(out_ptr);
        ww_wasm_free(req_buf);
        ww_wasm_free(op_buf);
        std::cout << rc << '\t' << resp << '\n';
    }
    return 0;
}
