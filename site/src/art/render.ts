import wasmUrl from "./compose.wasm?url";
import type { Piece } from "../chain";

interface Ex {
  memory: WebAssembly.Memory;
  img_w(): number; img_h(): number; img_ptr(): number; frame_ptr(): number; frame(): void;
  floor_ptr(i: number): number; floor_size(): number; set_count(n: number): void; set_foundation(v: number): void;
  render_at(phase: number): void; phase_of(hour: number): number;
}

let ex: Ex | null = null;
let loading: Promise<Ex> | null = null;

export const loadArt = () => (loading ??= fetch(wasmUrl).then((r) => r.arrayBuffer()).then((b) => WebAssembly.instantiate(b, {})).then((r) => (ex = r.instance.exports as unknown as Ex)));

export const PHASES = ["day", "dawn", "dusk", "night"] as const;
export const lightOf = (piece: Piece) => (ex && piece.floors.length ? PHASES[ex.phase_of(piece.floors[piece.floors.length - 1].hour)] : null);

function load(e: Ex, piece: Piece) {
  e.set_count(piece.floors.length);
  e.set_foundation(Number(piece.foundation > 0xffffffffn ? 0xffffffffn : piece.foundation));
  const size = e.floor_size();
  piece.floors.forEach((f, i) => {
    const p = e.floor_ptr(i), v = new Uint8Array(e.memory.buffer, p, size), dv = new DataView(e.memory.buffer);
    v.set(f.sig, 0); v.set(f.producer, 64); v.set(f.hash, 96);
    dv.setUint32(p + 128, f.hour, true); dv.setInt32(p + 132, f.x, true); dv.setUint32(p + 136, f.w, true); dv.setInt32(p + 140, f.dx, true);
  });
}

export function paint(canvas: HTMLCanvasElement, piece: Piece, mode: "full" | "frame", phase = -1) {
  if (!ex) return false;
  load(ex, piece);
  ex.render_at(phase);
  const framed = mode === "frame";
  if (framed) ex.frame();
  const W = ex.img_w(), H = framed ? 1024 : ex.img_h();
  canvas.width = W; canvas.height = H;
  const px = new Uint8ClampedArray(ex.memory.buffer, framed ? ex.frame_ptr() : ex.img_ptr(), W * H * 4).slice();
  canvas.getContext("2d")?.putImageData(new ImageData(px, W, H), 0, 0);
  return true;
}
