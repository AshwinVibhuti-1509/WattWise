"""Generate standalone offline HTML (with embedded verified WASM + CSP hashes) and wasm-manifest.js."""
from pathlib import Path
import base64
import hashlib

root = Path(__file__).resolve().parent
wasm_bin = root / 'wasm/wattwise_wasm.wasm'
wasm_js = root / 'wasm/wattwise_wasm.js'
if not wasm_bin.is_file() or not wasm_js.is_file():
    raise SystemExit('Missing compiled WASM assets in dashboard/wasm/. Run build_wasm first.')

wasm_bytes = wasm_bin.read_bytes()
wasm_sha256 = hashlib.sha256(wasm_bytes).hexdigest()
wasm_b64 = base64.b64encode(wasm_bytes).decode('ascii')

# Static-hosting manifest (no embedded WASM bytes; used when serving multi-file website).
manifest_js = f"'use strict';\nwindow.WW_EXPECTED_WASM_SHA256 = '{wasm_sha256}';\n"
(root / 'scripts/wasm-manifest.js').write_text(manifest_js, encoding='utf-8')

# Offline standalone manifest embeds the verified WASM bytes directly.
offline_manifest_js = (
    "'use strict';\n"
    f"window.WW_EXPECTED_WASM_SHA256 = '{wasm_sha256}';\n"
    f"window.WW_EMBEDDED_WASM_B64 = '{wasm_b64}';\n"
)

s = (root / 'index.template.html').read_text(encoding='utf-8')
css = (root / 'styles/main.css').read_text(encoding='utf-8')
s = s.replace('<link rel="stylesheet" href="styles/main.css">', '<style>' + css + '</style>')

hashes = []

def inline_script(placeholder, code):
    global s
    if '</script' in code.lower():
        raise ValueError(f'Unsafe closing script literal in {placeholder}')
    digest = base64.b64encode(hashlib.sha256(code.encode('utf-8')).digest()).decode('ascii')
    hashes.append(f"'sha256-{digest}'")
    s = s.replace(placeholder, '<script>' + code + '</script>')

inline_script('<script src="wasm/wattwise_wasm.js"></script>', wasm_js.read_text(encoding='utf-8'))
inline_script('<script src="scripts/wasm-manifest.js"></script>', offline_manifest_js)
for name in ['wasm-bridge', 'fixtures', 'core', 'reports', 'studio', 'app']:
    code = (root / f'scripts/{name}.js').read_text(encoding='utf-8')
    inline_script(f'<script src="scripts/{name}.js"></script>', code)

s = (
    s.replace("script-src 'self' 'wasm-unsafe-eval'", "script-src 'wasm-unsafe-eval' " + ' '.join(hashes))
     .replace("style-src 'self' 'unsafe-inline'", "style-src 'unsafe-inline'")
     .replace("img-src 'self' data:", "img-src 'self' data: file:")
     .replace("connect-src 'self'", "connect-src 'none'")
     .replace("font-src 'self'", "font-src 'self' file:")
)

(root / 'index.html').write_text(s, encoding='utf-8')
print(f'Built standalone offline dashboard/index.html ({len(s)} chars); WASM SHA-256: {wasm_sha256}')
