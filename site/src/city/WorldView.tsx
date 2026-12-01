import { useCallback, useEffect, useLayoutEffect, useRef, useState } from "react";
import type { ReactNode } from "react";
import type { Plot, World } from "../art/world";

interface View { s: number; x: number; y: number }
export interface WorldViewProps {
  world: World | null;
  focus?: number | null;
  focusZoom?: number;
  selected?: number | null;
  onSelect?: (id: number | null) => void;
  lit?: Set<number> | null;
  strips?: Map<number, string[]> | null;
  mark?: number | null;
  reveal?: number | null;
  minimap?: boolean;
  label?: (p: Plot) => string;
  inset?: { right: number; bottom: number };
  children?: ReactNode;
}

const MAX = 3;
const plotBox = (p: Plot) => {
  const h = p.piece ? Math.max(p.base - p.top, 20) + 10 : p.span * 1.1;
  return { x: p.cx - p.span / 2, y: p.base - h, w: p.span, h };
};

export function WorldView({ world, focus, focusZoom = 1.6, selected, onSelect, lit, strips, mark, reveal, minimap, label, inset, children }: WorldViewProps) {
  const box = useRef<HTMLDivElement>(null);
  const cv = useRef<HTMLCanvasElement>(null);
  const veil = useRef<HTMLCanvasElement>(null);
  const mini = useRef<HTMLCanvasElement>(null);
  const prev = useRef<World | null>(null);
  const [size, setSize] = useState({ w: 0, h: 0 });
  const [view, setView] = useState<View>({ s: 0, x: 0, y: 0 });
  const [hover, setHover] = useState<number | null>(null);
  const placed = useRef(false);
  const W = world?.W ?? 2400, H = world?.H ?? 1200;

  const fit = useCallback((w: number, h: number) => Math.max(w / W, h / H), [W, H]);
  const clamp = useCallback((v: View, w = size.w, h = size.h): View => {
    const s = Math.min(MAX, Math.max(fit(w, h), v.s));
    const cw = W * s, ch = H * s, r = inset?.right ?? 0, b = inset?.bottom ?? 0;
    return { s, x: cw <= w ? (w - cw) / 2 : Math.min(0, Math.max(w - r - cw, v.x)), y: ch <= h ? (h - ch) / 2 : Math.min(0, Math.max(h - b - ch, v.y)) };
  }, [W, H, fit, size.w, size.h, inset?.right, inset?.bottom]);

  useLayoutEffect(() => {
    const el = box.current;
    if (!el) return;
    const ro = new ResizeObserver(() => setSize({ w: el.clientWidth, h: el.clientHeight }));
    ro.observe(el);
    return () => ro.disconnect();
  }, []);

  const centerOn = useCallback((slot: number, s: number) => {
    const p = world?.plots[slot];
    if (!p) return;
    const b = plotBox(p);
    const r = inset?.right ?? 0, bt = inset?.bottom ?? 0;
    setView(clamp({ s, x: (size.w - r) / 2 - (b.x + b.w / 2) * s, y: (size.h - bt) * 0.62 - (b.y + b.h / 2) * s }));
  }, [world, clamp, size.w, size.h, inset?.right, inset?.bottom]);

  useEffect(() => {
    if (!size.w || !world) return;
    if (!placed.current) {
      placed.current = true;
      const f = fit(size.w, size.h);
      lastFocus.current = focus;
      if (focus != null) centerOn(focus, f * focusZoom);
      else setView(clamp({ s: f, x: (size.w - W * f) / 2, y: size.h - H * f }));
    } else setView((v) => clamp(v));
  }, [size.w, size.h, world, fit, clamp, W, H]);

  const lastFocus = useRef<number | null | undefined>(undefined);
  useEffect(() => {
    if (!placed.current || !size.w || !world) return;
    if (lastFocus.current === undefined) { lastFocus.current = focus; return; }
    if (focus === lastFocus.current) return;
    lastFocus.current = focus;
    if (focus != null) centerOn(focus, Math.max(view.s, fit(size.w, size.h) * focusZoom));
  }, [focus, world, size.w, size.h]);

  useEffect(() => {
    if (!world || !cv.current) return;
    const c = cv.current;
    const old = prev.current;
    if (reveal != null && old && veil.current) {
      const p = world.plots[reveal], b = plotBox(p);
      const top = Math.max(0, Math.floor(b.y - 40)), left = Math.max(0, Math.floor(b.x - 20)), w = Math.ceil(b.w + 40), h = Math.ceil(p.base - top + 4);
      const v = veil.current;
      v.width = w; v.height = h;
      const tmp = document.createElement("canvas");
      tmp.width = old.W; tmp.height = old.H;
      tmp.getContext("2d")?.putImageData(old.image, 0, 0);
      v.getContext("2d")?.drawImage(tmp, left, top, w, h, 0, 0, w, h);
      Object.assign(v.style, { left: `${left}px`, top: `${top}px`, width: `${w}px`, height: `${h}px`, display: "block" });
      if (!matchMedia("(prefers-reduced-motion: reduce)").matches) {
        v.animate([{ clipPath: "inset(0 0 0 0)" }, { clipPath: "inset(0 0 100% 0)" }], { duration: 1100, easing: "cubic-bezier(.23,1,.32,1)", fill: "forwards" }).finished.then(() => { v.style.display = "none"; }, () => undefined);
      } else v.style.display = "none";
    }
    c.width = world.W; c.height = world.H;
    c.getContext("2d")?.putImageData(world.image, 0, 0);
    if (mini.current) {
      const m = mini.current;
      m.width = 240; m.height = Math.round(240 * world.H / world.W);
      m.getContext("2d")?.drawImage(c, 0, 0, m.width, m.height);
    }
    prev.current = world;
  }, [world, reveal]);

  const toWorld = (px: number, py: number) => [(px - view.x) / view.s, (py - view.y) / view.s];
  const hit = (px: number, py: number) => {
    if (!world) return null;
    const [wx, wy] = toWorld(px, py);
    let best: Plot | null = null;
    for (const p of world.plots) {
      const b = plotBox(p);
      if (wx >= b.x && wx <= b.x + b.w && wy >= b.y && wy <= p.base + 8 && (!best || p.base > best.base)) best = p;
    }
    return best;
  };

  const ptrs = useRef(new Map<number, { x: number; y: number }>());
  const gesture = useRef<{ moved: number; dist: number; start: View; mid: [number, number] } | null>(null);
  const local = (e: { clientX: number; clientY: number }) => { const r = box.current!.getBoundingClientRect(); return { x: e.clientX - r.left, y: e.clientY - r.top }; };

  const zoomAt = (px: number, py: number, s: number, base = view) => {
    const ns = Math.min(MAX, Math.max(fit(size.w, size.h), s));
    setView(clamp({ s: ns, x: px - ((px - base.x) / base.s) * ns, y: py - ((py - base.y) / base.s) * ns }));
  };

  const onDown = (e: React.PointerEvent) => {
    (e.target as Element).setPointerCapture?.(e.pointerId);
    ptrs.current.set(e.pointerId, local(e));
    const pts = [...ptrs.current.values()];
    const dist = pts.length > 1 ? Math.hypot(pts[0].x - pts[1].x, pts[0].y - pts[1].y) : 0;
    const mid: [number, number] = pts.length > 1 ? [(pts[0].x + pts[1].x) / 2, (pts[0].y + pts[1].y) / 2] : [pts[0].x, pts[0].y];
    gesture.current = { moved: gesture.current?.moved ?? 0, dist, start: view, mid };
  };
  const onMove = (e: React.PointerEvent) => {
    const p = local(e);
    if (!ptrs.current.has(e.pointerId)) { const h = hit(p.x, p.y); setHover(h ? h.id : null); return; }
    const last = ptrs.current.get(e.pointerId)!;
    ptrs.current.set(e.pointerId, p);
    const g = gesture.current;
    if (!g) return;
    const pts = [...ptrs.current.values()];
    if (pts.length > 1 && g.dist) {
      const d = Math.hypot(pts[0].x - pts[1].x, pts[0].y - pts[1].y);
      g.moved += 10;
      zoomAt(g.mid[0], g.mid[1], g.start.s * (d / g.dist), g.start);
      return;
    }
    g.moved += Math.abs(p.x - last.x) + Math.abs(p.y - last.y);
    setView((v) => clamp({ s: v.s, x: v.x + p.x - last.x, y: v.y + p.y - last.y }));
  };
  const onUp = (e: React.PointerEvent) => {
    const g = gesture.current;
    ptrs.current.delete(e.pointerId);
    if (ptrs.current.size) return;
    gesture.current = null;
    if (g && g.moved < 6 && onSelect) { const p = local(e); const h = hit(p.x, p.y); onSelect(h ? h.id : null); }
  };

  useEffect(() => {
    const el = box.current;
    if (!el) return;
    const wheel = (e: WheelEvent) => { e.preventDefault(); const r = el.getBoundingClientRect(); zoomAt(e.clientX - r.left, e.clientY - r.top, view.s * Math.exp(-e.deltaY * 0.0015)); };
    el.addEventListener("wheel", wheel, { passive: false });
    return () => el.removeEventListener("wheel", wheel);
  });

  const s = view.s || 1;
  const t = (px: number) => px / s;
  const plots = world?.plots ?? [];
  const tagFor = (p: Plot) => (label ? label(p) : p.piece ? `No. ${p.id}` : `Plot ${p.id}`);
  const tag = (p: Plot, strong: boolean) => {
    const b = plotBox(p), x = p.cx, y = b.y - t(8), txt = tagFor(p), w = t(txt.length * 7.4 + 14);
    return (
      <g className={`tag${strong ? " strong" : ""}`} key={`t${p.id}`}>
        <line x1={x} y1={b.y} x2={x} y2={y - t(18)} />
        <rect x={x - w / 2} y={y - t(40)} width={w} height={t(22)} />
        <text x={x} y={y - t(25)} fontSize={t(12)}>{txt}</text>
      </g>
    );
  };
  const brackets = (p: Plot, cls: string) => {
    const b = plotBox(p), k = t(10);
    const d = `M${b.x},${b.y + k}V${b.y}H${b.x + k}M${b.x + b.w - k},${b.y}H${b.x + b.w}V${b.y + k}M${b.x + b.w},${b.y + b.h - k}V${b.y + b.h}H${b.x + b.w - k}M${b.x + k},${b.y + b.h}H${b.x}V${b.y + b.h - k}`;
    return <path key={`b${cls}${p.id}`} className={cls} d={d} />;
  };

  const vw = size.w / s, vh = size.h / s, vx = -view.x / s, vy = -view.y / s;

  return (
    <div className="world" ref={box} onPointerDown={onDown} onPointerMove={onMove} onPointerUp={onUp} onPointerCancel={onUp} onPointerLeave={() => setHover(null)}
      onDoubleClick={(e) => { const p = local(e); zoomAt(p.x, p.y, view.s * 1.8); }} style={{ cursor: hover != null ? "pointer" : "grab" }}>
      <div className="stage" style={{ width: W, height: H, transform: `translate(${view.x}px,${view.y}px) scale(${s})` }}>
        <canvas ref={cv} />
        <canvas ref={veil} className="veil" />
        <svg viewBox={`0 0 ${W} ${H}`} width={W} height={H}>
          {lit && (
            <>
              <mask id="lit">
                <rect width={W} height={H} fill="#fff" />
                {plots.filter((p) => lit.has(p.id)).map((p) => { const b = plotBox(p); return <rect key={p.id} x={b.x} y={b.y - 4} width={b.w} height={b.h + 12} fill="#000" />; })}
              </mask>
              <rect className="dim" width={W} height={H} mask="url(#lit)" />
            </>
          )}
          {strips && plots.map((p) => {
            const cols = strips.get(p.id);
            if (!cols || !p.piece) return null;
            const sz = t(7), gap = t(2), x = p.cx - sz / 2, y0 = p.top - t(8);
            return <g key={`s${p.id}`} className="strip">{cols.map((c, i) => <rect key={i} x={x} y={y0 - (i + 1) * (sz + gap)} width={sz} height={sz} fill={c} />)}</g>;
          })}
          {mark != null && plots[mark - 1] && (() => {
            const p = plots[mark - 1], b = plotBox(p);
            return <rect className="mark" x={b.x + 6} y={b.y} width={b.w - 12} height={b.h} />;
          })()}
          {plots.filter((p) => p.id === selected).map((p) => brackets(p, "sel"))}
          {plots.filter((p) => p.id === hover && p.id !== selected).map((p) => brackets(p, "hov"))}
          {plots.filter((p) => p.id === hover || p.id === selected || p.id === mark).map((p) => tag(p, p.id === selected || p.id === mark))}
          {children}
        </svg>
      </div>
      <div className="zoom" onPointerDown={(e) => e.stopPropagation()}>
        <button type="button" aria-label="Zoom in" onClick={() => zoomAt(size.w / 2, size.h / 2, view.s * 1.5)}>+</button>
        <button type="button" aria-label="Zoom out" onClick={() => zoomAt(size.w / 2, size.h / 2, view.s / 1.5)}>−</button>
        <button type="button" onClick={() => { const f = fit(size.w, size.h); setView(clamp({ s: f, x: (size.w - W * f) / 2, y: size.h - H * f })); }}>Fit</button>
      </div>
      {minimap && (
        <div className="mini" onPointerDown={(e) => {
          e.stopPropagation();
          const r = e.currentTarget.getBoundingClientRect();
          const wx = ((e.clientX - r.left) / r.width) * W, wy = ((e.clientY - r.top) / r.height) * H;
          setView(clamp({ s: view.s, x: size.w / 2 - wx * view.s, y: size.h / 2 - wy * view.s }));
        }}>
          <canvas ref={mini} />
          <i style={{ left: `${(vx / W) * 100}%`, top: `${(vy / H) * 100}%`, width: `${Math.min(100, (vw / W) * 100)}%`, height: `${Math.min(100, (vh / H) * 100)}%` }} />
        </div>
      )}
    </div>
  );
}
