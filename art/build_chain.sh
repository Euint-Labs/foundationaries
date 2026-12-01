set -e
cd "$(dirname "$0")"
CLANG="${CLANG:-clang}"
"$CLANG" --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wconversion -Werror \
  -I../program/examples -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=65536 -o compose.wasm ../program/examples/fnd_art.c fnd_el.c fnd_compose.c compose_api.c
python -I -c "
import base64
t=open('chain.template.html',encoding='utf-8').read()
w=base64.b64encode(open('compose.wasm','rb').read()).decode()
j=open('../chain/pieces.json',encoding='utf-8').read()
open('chain.html','w',encoding='utf-8',newline='\n').write(t.replace('__WASM_B64__',w).replace('__CHAIN_JSON__',j))
"
ls -la compose.wasm chain.html
