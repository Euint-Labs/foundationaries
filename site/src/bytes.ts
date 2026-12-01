import { Pubkey } from "@thru/sdk";

export const bytesOf = (a: string) => Pubkey.from(a).toBytes();
export const addrOf = (b: Uint8Array) => Pubkey.from(b).toThruFmt();
const cmp = (a: Uint8Array, b: Uint8Array) => { for (let i = 0; i < 32; i++) if (a[i] !== b[i]) return a[i] - b[i]; return 0; };
export const sortKeys = (keys: string[]) => [...new Set(keys)].sort((x, y) => cmp(bytesOf(x), bytesOf(y)));
export const b64 = (b: Uint8Array) => { let s = ""; for (const x of b) s += String.fromCharCode(x); return btoa(s); };
export const unb64 = (s: string) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
export const le = (n: number | bigint, size: number) => { const b = new Uint8Array(size); let v = BigInt(n); for (let i = 0; i < size; i++) { b[i] = Number(v & 255n); v >>= 8n; } return b; };
export const cat = (...parts: Uint8Array[]) => { const o = new Uint8Array(parts.reduce((a, p) => a + p.length, 0)); let k = 0; for (const p of parts) { o.set(p, k); k += p.length; } return o; };
export const seed32 = (label: string, id?: number) => { const b = new Uint8Array(32); b.set(new TextEncoder().encode(label)); if (id !== undefined) b.set(le(id, 4), 8); return b; };
export async function pda(program: string, seed: Uint8Array) {
  return addrOf(new Uint8Array(await crypto.subtle.digest("SHA-256", cat(bytesOf(program), new Uint8Array([0]), seed))));
}
export const short = (a: string) => `${a.slice(0, 6)}…${a.slice(-4)}`;
export const hex = (b: Uint8Array) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
