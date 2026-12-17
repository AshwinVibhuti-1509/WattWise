'use strict';
(() => {
    const EXPECTED_ABI = 2;
    const EXPECTED_ENGINE_VERSION = '2.0.0-rc2';

    // Pure-JS SHA-256 (FIPS 180-4) so module byte verification works synchronously
    // even in non-secure contexts (e.g. file://) where crypto.subtle may be absent.
    const K = new Uint32Array([
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    ]);

    function sha256Hex(bytes) {
        const len = bytes.length;
        const bitLen = len * 8;
        const paddedLen = Math.ceil((len + 9) / 64) * 64;
        const padded = new Uint8Array(paddedLen);
        padded.set(bytes);
        padded[len] = 0x80;
        const view = new DataView(padded.buffer);
        view.setUint32(paddedLen - 8, Math.floor(bitLen / 0x100000000), false);
        view.setUint32(paddedLen - 4, bitLen >>> 0, false);

        const h = new Uint32Array([
            0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
            0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
        ]);
        const w = new Uint32Array(64);
        const rotr = (x, n) => (x >>> n) | (x << (32 - n));

        for (let off = 0; off < paddedLen; off += 64) {
            for (let i = 0; i < 16; i++) w[i] = view.getUint32(off + i * 4, false);
            for (let i = 16; i < 64; i++) {
                const s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >>> 3);
                const s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >>> 10);
                w[i] = (w[i - 16] + s0 + w[i - 7] + s1) >>> 0;
            }
            let [a, b, c, d, e, f, g, hh] = h;
            for (let i = 0; i < 64; i++) {
                const S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
                const ch = (e & f) ^ (~e & g);
                const temp1 = (hh + S1 + ch + K[i] + w[i]) >>> 0;
                const S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
                const maj = (a & b) ^ (a & c) ^ (b & c);
                const temp2 = (S0 + maj) >>> 0;
                hh = g; g = f; f = e; e = (d + temp1) >>> 0;
                d = c; c = b; b = a; a = (temp1 + temp2) >>> 0;
            }
            h[0] = (h[0] + a) >>> 0; h[1] = (h[1] + b) >>> 0;
            h[2] = (h[2] + c) >>> 0; h[3] = (h[3] + d) >>> 0;
            h[4] = (h[4] + e) >>> 0; h[5] = (h[5] + f) >>> 0;
            h[6] = (h[6] + g) >>> 0; h[7] = (h[7] + hh) >>> 0;
        }
        return Array.from(h, v => v.toString(16).padStart(8, '0')).join('');
    }

    function decodeBase64(b64) {
        const bin = atob(b64);
        const out = new Uint8Array(bin.length);
        for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
        return out;
    }

    const encoder = new TextEncoder();
    const decoder = new TextDecoder('utf-8', { fatal: true });
    const listeners = new Set();

    const state = {
        status: 'initializing', // 'initializing' | 'active' | 'failed'
        error: null,
        deliveryMode: null,
        wasmSha256: null,
        wasmBytes: 0,
        abiVersion: null,
        engineInfo: null,
        capabilities: [],
        sizeofLongDouble: null,
        callCount: 0,
        activeAllocations: 0,
        operationCounts: {},
        lastOp: null,
        initializedAt: null
    };

    let mod = null;
    let initPromise = null;

    function notify() {
        for (const fn of listeners) {
            try { fn({ ...state }); } catch {}
        }
    }

    function rawInvoke(targetMod, op, payload) {
        const opBytes = encoder.encode(op);
        const reqBytes = encoder.encode(JSON.stringify(payload ?? {}));
        const opPtr = targetMod._ww_wasm_alloc(opBytes.length);
        const reqPtr = targetMod._ww_wasm_alloc(reqBytes.length);
        const outPtrPtr = targetMod._ww_wasm_alloc(4);
        const outLenPtr = targetMod._ww_wasm_alloc(4);
        if (!opPtr || !reqPtr || !outPtrPtr || !outLenPtr) {
            if (opPtr) targetMod._ww_wasm_free(opPtr);
            if (reqPtr) targetMod._ww_wasm_free(reqPtr);
            if (outPtrPtr) targetMod._ww_wasm_free(outPtrPtr);
            if (outLenPtr) targetMod._ww_wasm_free(outLenPtr);
            throw new Error('WASM heap allocation failed');
        }
        let respPtr = 0;
        let respLen = 0;
        let rc = 5;
        let respText = '';
        try {
            targetMod.HEAPU8.set(opBytes, opPtr);
            targetMod.HEAPU8.set(reqBytes, reqPtr);
            targetMod.HEAPU32[outPtrPtr >> 2] = 0;
            targetMod.HEAPU32[outLenPtr >> 2] = 0;
            rc = targetMod._ww_wasm_invoke(opPtr, opBytes.length, reqPtr, reqBytes.length, outPtrPtr, outLenPtr);
            respPtr = targetMod.HEAPU32[outPtrPtr >> 2];
            respLen = targetMod.HEAPU32[outLenPtr >> 2];
            if (respPtr && respLen > 0) {
                respText = decoder.decode(targetMod.HEAPU8.subarray(respPtr, respPtr + respLen));
            }
        } finally {
            if (respPtr) targetMod._ww_wasm_free(respPtr);
            targetMod._ww_wasm_free(outLenPtr);
            targetMod._ww_wasm_free(outPtrPtr);
            targetMod._ww_wasm_free(reqPtr);
            targetMod._ww_wasm_free(opPtr);
        }

        state.callCount = Number(targetMod._ww_wasm_call_count());
        state.activeAllocations = Number(targetMod._ww_wasm_active_allocations());
        state.lastOp = op;
        state.operationCounts[op] = (state.operationCounts[op] || 0) + 1;

        if (!respText) {
            throw new Error('C++ WASM bridge error code ' + rc);
        }
        const parsed = JSON.parse(respText);

        if (rc !== 0 || !parsed.ok) {
            const err = new Error(parsed.error || ('C++ WASM error code ' + rc));
            err.wasmCode = rc;
            err.errorType = parsed.errorType || 'wasm_error';
            throw err;
        }
        return parsed;
    }

    function invoke(op, payload) {
        if (state.status !== 'active' || !mod) {
            throw new Error('C++17 / WebAssembly engine is unavailable' + (state.error ? ': ' + state.error : ' (initializing)'));
        }
        const result = rawInvoke(mod, op, payload);
        notify();
        return result;
    }

    async function loadAndVerify() {
        try {
            if (window.WW_WASM_FORCE_FAIL) {
                throw new Error(String(window.WW_WASM_FORCE_FAIL));
            }
            if (typeof window.createWattWiseWasm !== 'function') {
                throw new Error('Emscripten loader (createWattWiseWasm) is missing');
            }

            let wasmBytes;
            if (typeof window.WW_EMBEDDED_WASM_B64 === 'string' && window.WW_EMBEDDED_WASM_B64.length > 0) {
                wasmBytes = decodeBase64(window.WW_EMBEDDED_WASM_B64);
                state.deliveryMode = 'Offline embedded binary (zero network)';
            } else {
                const url = window.WW_WASM_URL || 'wasm/wattwise_wasm.wasm';
                const resp = await fetch(url, { credentials: 'same-origin' });
                if (!resp.ok) {
                    throw new Error('Failed to load WebAssembly module (' + url + '): HTTP ' + resp.status);
                }
                wasmBytes = new Uint8Array(await resp.arrayBuffer());
                state.deliveryMode = 'Same-origin HTTP/HTTPS fetch (' + url + ')';
            }

            const actualSha = sha256Hex(wasmBytes);
            if (window.WW_EXPECTED_WASM_SHA256 && actualSha !== String(window.WW_EXPECTED_WASM_SHA256).toLowerCase()) {
                throw new Error('WebAssembly module SHA-256 mismatch');
            }

            let instantiateReject = null;
            const instantiatePromise = window.createWattWiseWasm({
                instantiateWasm(imports, successCallback) {
                    WebAssembly.instantiate(wasmBytes, imports).then(
                        result => successCallback(result.instance, result.module),
                        err => { if (instantiateReject) instantiateReject(err); }
                    );
                    return {};
                }
            });

            const candidateMod = await Promise.race([
                instantiatePromise,
                new Promise((_, reject) => { instantiateReject = reject; })
            ]);

            const abi = candidateMod._ww_wasm_api_version();
            if (abi !== EXPECTED_ABI) {
                throw new Error('Unexpected WASM ABI version: ' + abi);
            }
            const infoStr = candidateMod.UTF8ToString(candidateMod._ww_wasm_engine_info());
            const info = JSON.parse(infoStr);
            if (info.version !== EXPECTED_ENGINE_VERSION) {
                throw new Error('Unexpected engine version: ' + info.version);
            }

            const ping = rawInvoke(candidateMod, 'ping', {});
            mod = candidateMod;
            state.status = 'active';
            state.error = null;
            state.wasmSha256 = actualSha;
            state.wasmBytes = wasmBytes.length;
            state.abiVersion = abi;
            state.engineInfo = info;
            state.capabilities = ping.capabilities || [];
            state.sizeofLongDouble = ping.sizeofLongDouble;
            state.initializedAt = new Date().toISOString();
            notify();
            return { ...state };
        } catch (err) {
            mod = null;
            state.status = 'failed';
            state.error = err && err.message ? err.message : String(err);
            notify();
            return { ...state };
        }
    }

    function init() {
        if (!initPromise) {
            initPromise = loadAndVerify();
        }
        return initPromise;
    }

    window.WWWasm = {
        init,
        ready: () => init(),
        invoke,
        stats: () => invoke('stats', {}),
        ping: () => invoke('ping', {}),
        onChange(fn) {
            listeners.add(fn);
            return () => listeners.delete(fn);
        },
        getState() {
            return { ...state, operationCounts: { ...state.operationCounts }, capabilities: [...state.capabilities] };
        },
        isActive() {
            return state.status === 'active' && mod !== null;
        }
    };

    window.WWEngineReady = init();
})();
