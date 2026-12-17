#pragma once
#include <cstddef>
#include <cstdint>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WW_WASM_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define WW_WASM_EXPORT
#endif

extern "C" {

WW_WASM_EXPORT int ww_wasm_api_version() noexcept;
WW_WASM_EXPORT const char* ww_wasm_engine_info() noexcept;
WW_WASM_EXPORT std::uint8_t* ww_wasm_alloc(std::size_t bytes) noexcept;
WW_WASM_EXPORT void ww_wasm_free(std::uint8_t* ptr) noexcept;
WW_WASM_EXPORT std::uint64_t ww_wasm_call_count() noexcept;
WW_WASM_EXPORT std::uint64_t ww_wasm_active_allocations() noexcept;
WW_WASM_EXPORT int ww_wasm_invoke(
    const char* op_ptr,
    std::size_t op_len,
    const char* req_ptr,
    std::size_t req_len,
    std::uint8_t** out_ptr,
    std::uint32_t* out_len) noexcept;

}  // extern "C"
