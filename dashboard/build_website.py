"""Build deployment-ready static-hosting website directory (relative assets, same-origin WASM fetch)."""
from pathlib import Path
import hashlib
import shutil
import sys

root = Path(__file__).resolve().parent
out = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else root.parent / 'website'

wasm_bin = root / 'wasm/wattwise_wasm.wasm'
wasm_js = root / 'wasm/wattwise_wasm.js'
if not wasm_bin.is_file() or not wasm_js.is_file():
    raise SystemExit('Missing compiled WASM assets in dashboard/wasm/. Run build_wasm first.')

wasm_sha256 = hashlib.sha256(wasm_bin.read_bytes()).hexdigest()
manifest_js = f"'use strict';\nwindow.WW_EXPECTED_WASM_SHA256 = '{wasm_sha256}';\n"
(root / 'scripts/wasm-manifest.js').write_text(manifest_js, encoding='utf-8')

for sub in ('', 'styles', 'scripts', 'wasm'):
    (out / sub).mkdir(parents=True, exist_ok=True)

shutil.copy2(root / 'index.template.html', out / 'index.html')
shutil.copy2(root / 'styles/main.css', out / 'styles/main.css')
shutil.copy2(wasm_js, out / 'wasm/wattwise_wasm.js')
shutil.copy2(wasm_bin, out / 'wasm/wattwise_wasm.wasm')
for name in ['wasm-manifest', 'wasm-bridge', 'fixtures', 'core', 'reports', 'studio', 'app']:
    shutil.copy2(root / f'scripts/{name}.js', out / f'scripts/{name}.js')

notices = root.parent / 'THIRD-PARTY-NOTICES.txt'
if notices.is_file():
    shutil.copy2(notices, out / 'THIRD-PARTY-NOTICES.txt')

print(f'Built static-hosting website -> {out} (WASM SHA-256: {wasm_sha256})')
