import { useEffect, useRef, useState } from "react";
import type { ReactNode } from "react";
import type { Flow } from "./flows";
import { txUrl } from "./config";

export function TxRail({ steps, flow }: { steps: string[]; flow: Flow | null }) {
  const at = flow?.step ?? 0;
  const failed = flow?.phase === "fail";
  const done = flow?.phase === "done";
  return (
    <div className="rail">
      <ol>
        {steps.map((s, i) => {
          const cls = failed && i === at ? "bad" : i < at || (done && i === at) ? "done" : i === at && flow ? "now" : "";
          return <li key={s} className={cls}><span>{String(i + 1).padStart(2, "0")}</span>{s}<i /></li>;
        })}
      </ol>
      <p className={`rail-status${failed ? " bad" : ""}`} role="status" aria-live="polite">
        {flow?.message}
        {flow?.hash && flow.hash !== "sim" && <a href={txUrl(flow.hash)} target="_blank" rel="noreferrer">Transaction</a>}
      </p>
    </div>
  );
}

export function Rows({ rows }: { rows: Array<[string, ReactNode]> }) {
  return <dl className="rows">{rows.map(([k, v]) => <div key={k}><dt>{k}</dt><dd>{v}</dd></div>)}</dl>;
}

export function HoldButton({ onConfirm, disabled, children, ms = 2000 }: { onConfirm: () => void; disabled?: boolean; children: ReactNode; ms?: number }) {
  const [holding, setHolding] = useState(false);
  const timer = useRef<ReturnType<typeof setTimeout> | null>(null);
  const stop = () => { if (timer.current) clearTimeout(timer.current); timer.current = null; setHolding(false); };
  const start = () => {
    if (disabled || timer.current) return;
    setHolding(true);
    timer.current = setTimeout(() => { timer.current = null; setHolding(false); onConfirm(); }, ms);
  };
  useEffect(() => stop, []);
  return (
    <button type="button" className={`go hold${holding ? " holding" : ""}`} style={{ ["--hold" as string]: `${ms}ms` }} disabled={disabled}
      onPointerDown={(e) => { e.currentTarget.setPointerCapture(e.pointerId); start(); }} onPointerUp={stop} onPointerCancel={stop} onPointerLeave={stop}
      onKeyDown={(e) => { if ((e.key === " " || e.key === "Enter") && !e.repeat) { e.preventDefault(); start(); } }}
      onKeyUp={(e) => { if (e.key === " " || e.key === "Enter") stop(); }} onContextMenu={(e) => e.preventDefault()}>
      <span className="hold-fill" aria-hidden="true" />
      <span className="hold-label">{children}</span>
    </button>
  );
}

const calm = () => matchMedia("(prefers-reduced-motion: reduce)").matches;
const EASE = "cubic-bezier(.23,1,.32,1)";
const MOVE = "cubic-bezier(.77,0,.175,1)";
const gauss = (sd: number) => { const u = 1 - Math.random(), v = Math.random(); return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v) * sd; };
const mid = (el: Element) => { const r = el.getBoundingClientRect(); return [r.left + r.width / 2, r.top + r.height / 2]; };
const dot = (x: number, y: number, w: number, h: number, color: string) => {
  const p = document.createElement("span");
  p.className = "px";
  Object.assign(p.style, { left: `${x}px`, top: `${y}px`, width: `${w}px`, height: `${h}px`, background: color });
  document.body.appendChild(p);
  return p;
};

function sample(src: HTMLCanvasElement, cols: number) {
  const r = src.getBoundingClientRect();
  const rows = Math.max(1, Math.round(cols * (r.height / r.width)));
  const c = document.createElement("canvas");
  c.width = cols; c.height = rows;
  const g = c.getContext("2d");
  if (!g) return null;
  g.drawImage(src, 0, 0, cols, rows);
  return { r, cols, rows, data: g.getImageData(0, 0, cols, rows).data };
}

export function assemble(target: HTMLCanvasElement | null, cols = 22): Promise<void> {
  if (!target || calm()) return Promise.resolve();
  const s = sample(target, cols);
  if (!s) return Promise.resolve();
  const { r, rows, data } = s;
  const cw = r.width / cols, ch = r.height / rows;
  const [a, b] = [r.left + r.width / 2, r.bottom + 40];
  const prev = target.style.opacity;
  target.style.opacity = "0";
  const ps: HTMLElement[] = [];
  const out: Promise<unknown>[] = [];
  for (let j = 0; j < rows; j++) for (let i = 0; i < cols; i++) {
    const k = (j * cols + i) * 4;
    if (data[k + 3] < 40) continue;
    const tx = r.left + i * cw, ty = r.top + j * ch;
    const p = dot(tx, ty, cw + 0.5, ch + 0.5, `rgb(${data[k]},${data[k + 1]},${data[k + 2]})`);
    ps.push(p);
    out.push(p.animate([{ transform: `translate(${a - tx + gauss(18)}px,${b - ty + gauss(12)}px) scale(.3)`, opacity: 0 }, { transform: "none", opacity: 1 }], { duration: 900, delay: (rows - j) * (500 / rows) + i * 4, easing: EASE, fill: "backwards" }).finished.catch(() => undefined));
  }
  return Promise.all(out).then(() => { target.style.opacity = prev; setTimeout(() => ps.forEach((p) => p.remove()), 200); });
}

export function shatter(from: HTMLCanvasElement | null, to: Element | null, cols = 18): Promise<void> {
  if (!from || !to || calm()) return Promise.resolve();
  const s = sample(from, cols);
  if (!s) return Promise.resolve();
  const { r, rows, data } = s;
  const cw = r.width / cols, ch = r.height / rows;
  const [x, y] = mid(to);
  const prev = from.style.opacity;
  from.style.opacity = "0";
  const out: Promise<unknown>[] = [];
  for (let j = 0; j < rows; j++) for (let i = 0; i < cols; i++) {
    const k = (j * cols + i) * 4;
    if (data[k + 3] < 40) continue;
    const sx = r.left + i * cw, sy = r.top + j * ch;
    const p = dot(sx, sy, cw, ch, `rgb(${data[k]},${data[k + 1]},${data[k + 2]})`);
    const d = Math.hypot(i - cols / 2, j - rows / 2);
    out.push(p.animate([{ transform: "none", opacity: 1 }, { transform: `translate(${gauss(14)}px,${gauss(10) - 16}px) rotate(${gauss(30)}deg)`, opacity: 1, offset: 0.25 }, { transform: `translate(${x - sx + gauss(6)}px,${y - sy + gauss(4)}px) scale(.35) rotate(${gauss(90)}deg)`, opacity: 0 }], { duration: 1050, delay: d * 18, easing: MOVE, fill: "forwards" }).finished.catch(() => undefined).then(() => p.remove()));
  }
  return Promise.all(out).then(() => { from.style.opacity = prev; });
}

const BAND = ["#f59ad6", "#93e6df", "#b8acff", "#ffd36b"];
export function stream(from: Element | null, to: Element | null, n = 14): Promise<void> {
  if (!from || !to || calm()) return Promise.resolve();
  const [a, b] = mid(from), [x, y] = mid(to);
  const arc = -Math.min(90, Math.abs(x - a) * 0.25 + 30);
  const out: Promise<unknown>[] = [];
  for (let i = 0; i < n; i++) {
    const s = 5 + Math.round(Math.random() * 3);
    const p = dot(a - s / 2 + gauss(10), b - s / 2 + gauss(5), s, s, BAND[i % 4]);
    const dx = x - a + gauss(4), dy = y - b + gauss(3);
    out.push(p.animate([{ transform: "translate(0,0) scale(.4)", opacity: 0 }, { transform: `translate(${dx * 0.5}px,${dy * 0.5 + arc}px) scale(1)`, opacity: 1, offset: 0.5 }, { transform: `translate(${dx}px,${dy}px) scale(.5)`, opacity: 0 }], { duration: 820, delay: i * 38, easing: MOVE, fill: "forwards" }).finished.catch(() => undefined).then(() => p.remove()));
  }
  return Promise.all(out).then(() => undefined);
}

export function ring(el: Element | null) {
  if (!el || calm()) return;
  el.classList.remove("ring");
  void (el as HTMLElement).offsetWidth;
  el.classList.add("ring");
  setTimeout(() => el.classList.remove("ring"), 1600);
}
