import { useEffect, useMemo, useState } from "react";
import { useNavigate, useParams } from "react-router-dom";
import { useChain } from "../state";
import { useWallet } from "../wallet";
import { latestHour, renderWorld, PHASE_NAMES } from "../art/world";
import type { World } from "../art/world";
import type { Piece } from "../chain";
import { hex, short } from "../bytes";
import { count } from "../format";
import { WorldView } from "./WorldView";
import { Inspector } from "./Inspector";
import { useActivity } from "../PieceActions";

type Layer = "none" | "producers" | "signers";
const INKS = ["#b4532e", "#2e5b4e", "#c4922f", "#2a6a93", "#7b3f5e", "#55606e", "#8a6a2f", "#3f7f7a"];
const STEP_MS = 700;
const when = (ns: bigint) => new Date(Number(ns / 1_000_000n)).toISOString().slice(0, 16).replace("T", " ");

interface Event { id: number; floor: number; t: bigint; signer: string }

export function City() {
  const { pieces, coll } = useChain();
  const { address } = useWallet();
  const params = useParams();
  const nav = useNavigate();
  const selected = params.id ? Number(params.id) : null;
  const [layer, setLayer] = useState<Layer>("none");
  const [focusKey, setFocusKey] = useState<string | null>(null);
  const [world, setWorld] = useState<World | null>(null);
  const [open, setOpen] = useState(false);
  const [query, setQuery] = useState("");
  const [replay, setReplay] = useState<number | null>(null);
  const [playing, setPlaying] = useState(false);
  const [narrow, setNarrow] = useState(() => matchMedia("(max-width: 900px)").matches);
  useEffect(() => {
    const mq = matchMedia("(max-width: 900px)");
    const on = () => setNarrow(mq.matches);
    mq.addEventListener("change", on);
    return () => mq.removeEventListener("change", on);
  }, []);

  const live = useMemo(() => pieces.filter((p) => p.live), [pieces]);
  const events = useMemo<Event[]>(() => live.flatMap((p) => p.floors.map((f, i) => ({ id: p.id, floor: i + 1, t: f.blockTime, signer: f.signer }))).sort((a, b) => (a.t < b.t ? -1 : a.t > b.t ? 1 : a.id - b.id)), [live]);

  const shown = useMemo<Piece[]>(() => {
    if (replay == null) return live;
    const upto = new Map<number, number>();
    for (const e of events.slice(0, replay + 1)) upto.set(e.id, e.floor);
    return live.filter((p) => upto.has(p.id)).map((p) => ({ ...p, floors: p.floors.slice(0, upto.get(p.id)), foundation: 0n }));
  }, [live, events, replay]);

  useEffect(() => {
    if (!pieces.length) return;
    let on = true;
    renderWorld(shown, "chain", replay != null).then((w) => { if (on) setWorld(w); });
    return () => { on = false; };
  }, [shown, replay, pieces.length]);

  useEffect(() => {
    if (!playing || replay == null) return;
    if (replay >= events.length - 1) { setPlaying(false); return; }
    const t = setTimeout(() => setReplay((r) => (r == null ? r : Math.min(events.length - 1, r + 1))), STEP_MS);
    return () => clearTimeout(t);
  }, [playing, replay, events.length, world]);

  const producers = useMemo(() => {
    const m = new Map<string, { key: string; floors: number; pieces: Set<number> }>();
    for (const p of shown) for (const f of p.floors) {
      const key = hex(f.producer);
      const e = m.get(key) ?? { key, floors: 0, pieces: new Set<number>() };
      e.floors++; e.pieces.add(p.id); m.set(key, e);
    }
    return [...m.values()].sort((a, b) => b.floors - a.floors).map((e, i) => ({ ...e, ink: INKS[i % INKS.length] }));
  }, [shown]);

  const signers = useMemo(() => {
    const m = new Map<string, { key: string; floors: number; pieces: Set<number> }>();
    for (const p of shown) for (const f of p.floors) {
      const e = m.get(f.signer) ?? { key: f.signer, floors: 0, pieces: new Set<number>() };
      e.floors++; e.pieces.add(p.id); m.set(f.signer, e);
    }
    return [...m.values()].sort((a, b) => b.floors - a.floors || (a.key === address ? -1 : 0));
  }, [shown, address]);

  const alongside = useMemo(() => {
    if (layer !== "signers" || !focusKey) return [];
    const mine = signers.find((s) => s.key === focusKey)?.pieces ?? new Set<number>();
    const m = new Map<string, number>();
    for (const p of shown) if (mine.has(p.id)) for (const f of p.floors) if (f.signer !== focusKey) m.set(f.signer, (m.get(f.signer) ?? 0) + 1);
    return [...m.entries()].sort((a, b) => b[1] - a[1]);
  }, [layer, focusKey, signers, shown]);

  const inkOf = useMemo(() => new Map(producers.map((p) => [p.key, p.ink])), [producers]);

  const { lit, strips } = useMemo(() => {
    if (layer === "producers") {
      const strips = new Map(shown.map((p) => [p.id, p.floors.map((f) => { const k = hex(f.producer); return !focusKey || focusKey === k ? inkOf.get(k) ?? "#888" : "rgba(128,128,128,.35)"; })]));
      const lit = focusKey ? new Set(producers.find((p) => p.key === focusKey)?.pieces ?? []) : null;
      return { lit, strips };
    }
    if (layer === "signers") {
      const who = focusKey ?? null;
      const strips = new Map(shown.map((p) => [p.id, p.floors.map((f) => (who && f.signer === who ? "var(--terra)" : who ? "rgba(128,128,128,.35)" : "var(--ink)"))]));
      const lit = who ? new Set(signers.find((s) => s.key === who)?.pieces ?? []) : null;
      return { lit, strips };
    }
    return { lit: null, strips: null };
  }, [layer, focusKey, shown, producers, signers, inkOf]);

  const piece = selected ? pieces.find((p) => p.id === selected) ?? null : null;
  const activity = useActivity(selected);
  const select = (id: number | null) => nav(id ? `/piece/${id}` : "/", { replace: true });
  const floors = shown.reduce((a, p) => a + p.floors.length, 0);

  const q = query.trim();
  const results = useMemo(() => {
    if (!q) return [];
    const out: Array<{ kind: "piece" | "builder" | "producer"; key: string; label: string; sub: string }> = [];
    const n = Number(q.replace(/^no\.?\s*/i, ""));
    if (Number.isInteger(n) && n > 0) { const p = live.find((x) => x.id === n); if (p) out.push({ kind: "piece", key: String(n), label: `No. ${n}`, sub: `${p.floors.length} floors` }); }
    const lq = q.toLowerCase();
    for (const s of signers) if (s.key.toLowerCase().includes(lq)) out.push({ kind: "builder", key: s.key, label: short(s.key), sub: `${s.floors} floors` });
    for (const h of live.map((p) => p.owner)) if (h.toLowerCase().includes(lq) && !out.some((o) => o.key === h)) { const ps = live.filter((p) => p.owner === h); out.push({ kind: "piece", key: String(ps[0].id), label: short(h), sub: `holds No. ${ps.map((p) => p.id).join(", ")}` }); }
    for (const p of producers) if (p.key.startsWith(lq)) out.push({ kind: "producer", key: p.key, label: p.key.slice(0, 8), sub: `validator · ${p.floors} floors` });
    return out.slice(0, 8);
  }, [q, live, signers, producers]);

  const pick = (r: (typeof results)[number]) => {
    setQuery("");
    if (r.kind === "piece") select(Number(r.key));
    else if (r.kind === "builder") { setLayer("signers"); setFocusKey(r.key); setOpen(true); }
    else { setLayer("producers"); setFocusKey(r.key); setOpen(true); }
  };

  const ev = replay != null ? events[replay] : null;

  return (
    <main className="city">
      <WorldView world={world} selected={selected} onSelect={select} lit={lit} strips={strips} reveal={(activity && selected) ? selected - 1 : null} minimap focus={selected ? selected - 1 : null} focusZoom={1.2} inset={piece ? (narrow ? { right: 0, bottom: innerHeight * 0.6 } : { right: 400, bottom: 0 }) : undefined} />
      {!world && <p className="loading">Surveying the town</p>}
      <aside className={`legend${open ? " open" : ""}${piece ? " under" : ""}`} onPointerDown={(e) => e.stopPropagation()}>
        <div className="figs">
          <p><b>{coll ? count(shown.length) : "-"}</b><small>buildings</small></p>
          <p><b>{coll ? count(floors) : "-"}</b><small>floors</small></p>
          <p><b>{count(signers.length)}</b><small>builders</small></p>
          <button type="button" className="fold" aria-expanded={open} onClick={() => setOpen(!open)}>{open ? "Close" : "Layers"}</button>
        </div>
        <div className="search">
          <input value={query} onChange={(e) => setQuery(e.target.value)} placeholder="No., wallet or validator" spellCheck={false} autoComplete="off" aria-label="Search the town" />
          {results.length > 0 && <ul>{results.map((r) => <li key={r.kind + r.key}><button type="button" onClick={() => pick(r)}><b>{r.label}</b><span>{r.sub}</span></button></li>)}</ul>}
        </div>
        <fieldset>
          <legend>Light</legend>
          <p className="light">{world ? PHASE_NAMES[world.phase] : "–"}<span>{shown.length ? `${String(latestHour(shown)).padStart(2, "0")}:00 UTC` : ""}</span></p>
        </fieldset>
        <fieldset>
          <legend>Layer</legend>
          <div className="seg">
            {(["none", "producers", "signers"] as Layer[]).map((l) => <button key={l} type="button" aria-pressed={layer === l} onClick={() => { setLayer(l); setFocusKey(l === "signers" && address && signers.some((s) => s.key === address) ? address : null); }}>{l === "none" ? "Plain" : l === "producers" ? "Validators" : "Builders"}</button>)}
          </div>
        </fieldset>
        {layer === "producers" && (
          <ul className="keys">
            {producers.map((p) => (
              <li key={p.key}>
                <button type="button" aria-pressed={focusKey === p.key} onClick={() => setFocusKey(focusKey === p.key ? null : p.key)}>
                  <i style={{ background: p.ink }} /><code>{p.key.slice(0, 8)}</code><span>{count(p.floors)} floors · {p.pieces.size}</span>
                </button>
              </li>
            ))}
          </ul>
        )}
        {layer === "signers" && (
          <>
            <ul className="keys">
              {signers.map((s) => (
                <li key={s.key}>
                  <button type="button" aria-pressed={focusKey === s.key} onClick={() => setFocusKey(focusKey === s.key ? null : s.key)}>
                    <code>{short(s.key)}</code>{s.key === address && <em>you</em>}<span>{count(s.floors)} floors · {s.pieces.size}</span>
                  </button>
                </li>
              ))}
            </ul>
            {alongside.length > 0 && (
              <fieldset>
                <legend>Built alongside</legend>
                <ul className="keys">
                  {alongside.map(([k, n]) => (
                    <li key={k}><button type="button" onClick={() => setFocusKey(k)}><code>{short(k)}</code>{k === address && <em>you</em>}<span>{n} shared {n === 1 ? "floor" : "floors"}</span></button></li>
                  ))}
                </ul>
              </fieldset>
            )}
          </>
        )}
        <fieldset>
          <legend>Replay</legend>
          <div className="seg">
            <button type="button" aria-pressed={replay != null} onClick={() => { if (replay == null) { setReplay(0); setPlaying(true); } else { setReplay(null); setPlaying(false); } }}>{replay == null ? "Replay the town" : "Back to now"}</button>
          </div>
        </fieldset>
      </aside>
      {replay != null && ev && (
        <div className="timeline" onPointerDown={(e) => e.stopPropagation()}>
          <button type="button" className="tl-play" onClick={() => { if (replay >= events.length - 1) setReplay(0); setPlaying(!playing); }} aria-label={playing ? "Pause" : "Play"}>{playing ? "Pause" : "Play"}</button>
          <input type="range" min={0} max={events.length - 1} value={replay} onChange={(e) => { setPlaying(false); setReplay(Number(e.target.value)); }} aria-label="Floor" />
          <p><b>{replay + 1}/{events.length}</b><span>Floor {ev.floor} on No. {ev.id}</span><span>{when(ev.t)} UTC</span><code>{short(ev.signer)}</code></p>
        </div>
      )}
      {piece && <Inspector piece={piece} inkOf={inkOf} onClose={() => select(null)} />}
    </main>
  );
}
