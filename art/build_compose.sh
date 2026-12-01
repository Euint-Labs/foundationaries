set -e
cd "$(dirname "$0")"
CLANG="${CLANG:-clang}"
"$CLANG" --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wconversion -Werror \
  -I../program/examples -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=65536 -o compose.wasm ../program/examples/fnd_art.c fnd_el.c fnd_compose.c compose_api.c
python -I -c "
import base64
t=open('compose.template.html',encoding='utf-8').read()
w=base64.b64encode(open('compose.wasm','rb').read()).decode()
open('compose.html','w',encoding='utf-8',newline='\n').write(t.replace('__WASM_B64__',w))
"
ls -la compose.wasm compose.html
