import wasmUrl from "./world.wasm?url";
import type { Piece } from "../chain";

interface WEx {
  memory: WebAssembly.Memory;
  world_ptr(): number; world_w(): number; world_h(): number; rows(): number; row_of(slot: number): number;
  floor_ptr(i: number): number; floor_size(): number; set_count(n: number): void; set_foundation(v: number): void; phase_of(hour: number): number;
  settle(): void;
  plot_cx(slot: number): number; plot_base(slot: number): number; plot_span(slot: number): number;
  world_begin(phase: number): void; world_row(k: number): void; world_place(slot: number): number;
}

export interface Plot { slot: number; id: number; cx: number; base: number; span: number; top: number; piece: Piece | null }
export interface World { W: number; H: number; image: ImageData; plots: Plot[]; phase: number }


let loading: Promise<WEx> | null = null;
const loadWorld = () => (loading ??= fetch(wasmUrl).then((r) => r.arrayBuffer()).then((b) => WebAssembly.instantiate(b, {})).then((r) => r.instance.exports as unknown as WEx));

export const PHASE_NAMES = ["Day", "Dawn", "Dusk", "Night"];

export function latestHour(pieces: Piece[]) {
  let best: { t: bigint; h: number } | null = null;
  for (const p of pieces) for (const f of p.floors) if (!best || f.blockTime > best.t) best = { t: f.blockTime, h: f.hour };
  return best?.h ?? new Date().getUTCHours();
}

function load(e: WEx, piece: Piece) {
  e.set_count(piece.floors.length);
  e.set_foundation(Number(piece.foundation > 0xffffffffn ? 0xffffffffn : piece.foundation));
  const size = e.floor_size();
  piece.floors.forEach((f, i) => {
    const p = e.floor_ptr(i), v = new Uint8Array(e.memory.buffer, p, size), dv = new DataView(e.memory.buffer);
    v.set(f.sig, 0); v.set(f.producer, 64); v.set(f.hash, 96);
    dv.setUint32(p + 128, f.hour, true); dv.setInt32(p + 132, f.x, true); dv.setUint32(p + 136, f.w, true); dv.setInt32(p + 140, f.dx, true);
  });
}

export async function renderWorld(pieces: Piece[], light: "chain" | "now" | number, history = false): Promise<World> {
  const e = await loadWorld();
  let slots = 0;
  while (e.row_of(slots) >= 0) slots++;
  const phase = light === "chain" ? e.phase_of(latestHour(pieces)) : light === "now" ? e.phase_of(new Date().getUTCHours()) : light;
  const byId = new Map(pieces.filter((p) => p.live).map((p) => [p.id, p]));
  const plots: Plot[] = Array.from({ length: slots }, (_, slot) => {
    const base = e.plot_base(slot);
    return { slot, id: slot + 1, cx: e.plot_cx(slot), base, span: e.plot_span(slot), top: base, piece: byId.get(slot + 1) ?? null };
  });
  e.world_begin(phase);
  for (let k = e.rows() - 1; k >= 0; k--) {
    e.world_row(k);
    for (const pl of plots) {
      if (e.row_of(pl.slot) !== k || !pl.piece) continue;
      load(e, pl.piece);
      if (history) e.settle();
      const high = e.world_place(pl.slot);
      if (high >= 0) pl.top = high;
    }
  }
  const W = e.world_w(), H = e.world_h();
  const image = new ImageData(new Uint8ClampedArray(e.memory.buffer, e.world_ptr(), W * H * 4).slice(), W, H);
  return { W, H, image, plots, phase };
}
