import { copyFileSync } from "node:fs";
for (const f of ["compose.wasm", "world.wasm"]) copyFileSync(new URL(`../../art/${f}`, import.meta.url), new URL(`../src/art/${f}`, import.meta.url));
console.log("art copied");
