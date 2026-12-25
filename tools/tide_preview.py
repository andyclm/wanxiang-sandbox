"""Build a self-contained browser edition from the same C sources as the device."""
import base64
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
BUILD.mkdir(exist_ok=True)
for cache in ('GLOBAL', 'LOCAL'):
    os.environ.setdefault(f'ZIG_{cache}_CACHE_DIR', str(BUILD / f'zig-{cache.lower()}'))
api = ('game_init game_tick game_input game_point game_draw game_load game_save '
       'game_scratch game_info game_status game_save_requested').split()
sources = ['tide_model', 'tide_land', 'tide_civ', 'tide_life', 'tide_era', 'tide_wild', 'tide_art', 'tide_font', 'tide_game']
wasm = BUILD / "atlas.wasm"
subprocess.run([sys.executable, '-m', 'ziglang', 'cc', '-target', 'wasm32-freestanding',
                '-std=c11', '-O2', '-fno-builtin', '-nostdlib', '-Wl,--no-entry', '-Wl,--export-memory',
                '-Wl,--strip-all', *['-Wl,--export='+name for name in api],
                *[f'main/{name}.c' for name in sources], 'tools/tide_web.c', '-o', str(wasm)],
               check=True, cwd=ROOT)
template = (ROOT / 'tools/tide_preview.html').read_text()
assert template.count('__WASM_BASE64__') == 1
page = template.replace('__WASM_BASE64__', base64.b64encode(wasm.read_bytes()).decode())
license = (ROOT / 'LICENSE').read_text() + '\n' + (ROOT / 'assets/fonts/OFL.txt').read_text()
page = page.replace('</body>', '<script type="text/plain" id="licenses">'+license+'</script>\n</body>')
output = BUILD / "Living-Atlas-2.0.html"
output.write_text(page, encoding='utf-8')
print(output, output.stat().st_size)
