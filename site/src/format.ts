import { THRU_DECIMALS } from "./config";

export function amount(raw: bigint, decimals = THRU_DECIMALS) {
  const base = 10n ** BigInt(decimals);
  const whole = raw / base, frac = raw % base;
  const w = whole.toLocaleString("en-US");
  if (!frac) return w;
  return `${w}.${frac.toString().padStart(decimals, "0").replace(/0+$/, "")}`;
}
export const thru = (raw: bigint) => amount(raw);
export const fnd = (raw: bigint) => amount(raw);
export const count = (n: number) => n.toLocaleString("en-US");

export function parseAmount(text: string, decimals = THRU_DECIMALS): bigint | null {
  const t = text.trim().replace(/,/g, "");
  if (!/^\d*(\.\d*)?$/.test(t) || t === "" || t === ".") return null;
  const [w, f = ""] = t.split(".");
  if (f.length > decimals) return null;
  return BigInt(w || "0") * 10n ** BigInt(decimals) + BigInt((f + "0".repeat(decimals)).slice(0, decimals) || "0");
}

export function brief(raw: bigint, decimals = THRU_DECIMALS) {
  const base = 10n ** BigInt(decimals);
  if (raw >= base) {
    const whole = raw / base, frac = (raw % base) * 100n / base;
    return frac ? `${whole.toLocaleString("en-US")}.${frac.toString().padStart(2, "0").replace(/0+$/, "")}` : whole.toLocaleString("en-US");
  }
  const full = amount(raw, decimals);
  const m = /^0\.(0*)(\d+)$/.exec(full);
  return m ? `0.${m[1]}${m[2].slice(0, 3)}` : full;
}
