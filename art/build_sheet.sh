set -e
cd "$(dirname "$0")"
CLANG="${CLANG:-clang}"
"$CLANG" --target=wasm32 -O2 -nostdlib -ffreestanding -fno-builtin -Wall -Wextra -Wconversion -Werror \
  -I../program/examples -Wl,--no-entry -Wl,--export-memory -Wl,-z,stack-size=65536 -o sheet.wasm fnd_el.c sheet_api.c
python -I -c "
import base64
t=open('sheet.template.html',encoding='utf-8').read()
w=base64.b64encode(open('sheet.wasm','rb').read()).decode()
open('sheet.html','w',encoding='utf-8',newline='\n').write(t.replace('__WASM_B64__',w))
"
ls -la sheet.wasm sheet.html
