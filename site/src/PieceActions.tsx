import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { Pubkey } from "@thru/sdk";
import type { Piece } from "./chain";
import { burnFor, demolishPlan, foundationPlan, guestsPlan, handPlan, signPlan } from "./actions";
import { amount, parseAmount, thru } from "./format";
import { live, showFlow, useFlow } from "./flows";
import type { Flow } from "./flows";
import { useChain } from "./state";
import { useTx } from "./tx";
import { useWallet } from "./wallet";
import { HoldButton, TxRail } from "./txflow";
import { short } from "./bytes";

const STEPS = ["Confirm", "Passkey", "Recording", "Done"];
const validAddress = (a: string) => { try { return Pubkey.from(a.trim()).toThruFmt() === a.trim(); } catch { return false; } };

function useFlows(id: number) {
  const keys = { sign: `p${id}:sign`, hand: `p${id}:hand`, base: `p${id}:base`, gone: `p${id}:gone`, door: `p${id}:door` };
  const sign = useFlow(keys.sign), hand = useFlow(keys.hand), base = useFlow(keys.base), gone = useFlow(keys.gone), door = useFlow(keys.door);
  useEffect(() => { const offs = Object.values(keys).map((k) => showFlow(k)); return () => offs.forEach((o) => o()); }, [id]);
  return { keys, sign, hand, base, gone, door, busy: [sign, hand, base, gone, door].some(live) };
}

export function useActivity(id: number | null) {
  const s = useFlow(`p${id}:sign`), h = useFlow(`p${id}:hand`), b = useFlow(`p${id}:base`), g = useFlow(`p${id}:gone`);
  return [s, h, b, g].find((f) => f && (f.phase === "pending" || f.phase === "done")) ?? null;
}

function Block({ title, children, flow }: { title: string; children: React.ReactNode; flow: Flow | null }) {
  return (
    <div className="act">
      <h4>{title}</h4>
      {children}
      {flow && <TxRail steps={STEPS} flow={flow} />}
    </div>
  );
}

const span = (ns: bigint) => { const m = Number(ns / 60_000_000_000n); return m >= 60 ? `${Math.floor(m / 60)}h ${m % 60}m` : `${Math.max(1, m)}m`; };

function useNow() {
  const [t, setT] = useState(() => BigInt(Date.now()) * 1_000_000n);
  useEffect(() => { const i = setInterval(() => setT(BigInt(Date.now()) * 1_000_000n), 30_000); return () => clearInterval(i); }, []);
  return t;
}

export function PieceActions({ piece }: { piece: Piece }) {
  const now = useNow();
  const { address } = useWallet();
  const { coll, balance, holdings } = useChain();
  const { run } = useTx();
  const f = useFlows(piece.id);
  const [to, setTo] = useState("");
  const [add, setAdd] = useState("");
  if (!piece.live) return null;
  if (!address) return null;

  const mine = piece.owner === address;
  const n = piece.floors.length;
  const mineFloors = piece.floors.filter((fl) => fl.signer === address);
  const signed = mineFloors.length > 0;
  const g = coll?.growth ?? null;
  const repeat = mine && signed && !!g;
  const burn = coll ? burnFor(n, coll.burnBase, coll.burnStep) * BigInt(repeat && g ? g.holderMult : 1) : 0n;
  const guestFee = !mine && g ? g.guestFee : 0n;
  const fndHave = holdings?.fnd ?? 0n;
  const full = coll ? n >= coll.maxFloors : false;
  const opensAt = repeat && g ? mineFloors[mineFloors.length - 1].blockTime + g.cooldownNs : 0n;
  const wait = opensAt > now ? opensAt - now : 0n;
  const signBlock = !coll ? "" : coll.paused ? "Floors are paused" : full ? "This building has all its floors"
    : !g ? (!mine ? "" : signed ? "You already laid a floor here. Hand it on so the next holder can." : !piece.signable ? "Hand it on so the next holder can lay a floor" : "")
    : !mine && signed ? "You already laid a floor here"
    : !mine && piece.guestsClosed ? "The holder has closed this building to guest floors"
    : wait > 0n ? `Your next floor here opens in ${span(wait)}`
    : "";
  const fundBlock = signBlock ? "" : coll?.fnd && fndHave < burn ? `Needs ${amount(burn)} FND. You have ${amount(fndHave)}.` : guestFee && balance != null && balance < guestFee ? `Needs ${thru(guestFee)} THRU for the guest fee` : "";
  const canSign = mine || !!g;
  const toOk = validAddress(to) && to.trim() !== address;
  const addRaw = parseAmount(add);
  const addBlock = !add ? "" : addRaw == null || addRaw === 0n ? "Enter an amount" : balance != null && addRaw > balance ? `This wallet has ${thru(balance)} THRU` : "";
  const fee = coll ? (piece.foundation * BigInt(coll.demolishBps)) / 10000n : 0n;

  return (
    <div className="acts-wrap">
      {canSign && (
        <Block title={mine ? `Floor ${n + 1}` : `Guest floor ${n + 1}`} flow={f.sign}>
          <dl className="facts small">
            <div><dt>Burns</dt><dd>{amount(burn)} FND{repeat && g ? ` · ${g.holderMult}× for a repeat floor` : ""}</dd></div>
            {guestFee > 0n && <div><dt>Into its foundation</dt><dd>{thru(guestFee)} THRU</dd></div>}
            <div><dt>You hold</dt><dd>{holdings?.fnd == null ? "No FND account" : `${amount(fndHave)} FND`}</dd></div>
          </dl>
          <button type="button" className="go" disabled={!!signBlock || !!fundBlock || f.busy} onClick={() => run(f.keys.sign, signPlan(piece.id))}>
            <span>{mine ? `Lay floor ${n + 1}` : "Lay a guest floor"}</span><em>{amount(burn)} FND</em>
          </button>
          {(signBlock || fundBlock) && <p className="why">{signBlock || fundBlock}{fundBlock && coll?.fnd && fndHave < burn ? <> <Link to="/fnd">Get FND</Link></> : null}</p>}
        </Block>
      )}
      {mine && g && (
        <Block title="Guest floors" flow={f.door}>
          <dl className="facts small"><div><dt>Now</dt><dd>{piece.guestsClosed ? "Closed, only you build here" : `Open · ${thru(g.guestFee)} THRU each into the foundation`}</dd></div></dl>
          <button type="button" className="go ghost" disabled={f.busy} onClick={() => run(f.keys.door, guestsPlan(piece.id, !piece.guestsClosed))}>
            <span>{piece.guestsClosed ? "Open to guests" : "Close to guests"}</span>
          </button>
        </Block>
      )}
      {mine && (
        <Block title="Hand on" flow={f.hand}>
          <label className="field"><span>To</span><input value={to} onChange={(e) => setTo(e.target.value)} placeholder="ta…" spellCheck={false} autoComplete="off" /></label>
          <button type="button" className="go ghost" disabled={!toOk || f.busy} onClick={() => run(f.keys.hand, handPlan(piece.id, to.trim()))}>
            <span>{toOk ? `Hand to ${short(to.trim())}` : "Hand on"}</span>
          </button>
          {to && !toOk && <p className="why">{to.trim() === address ? "That is this wallet" : "Not a Thru address"}</p>}
        </Block>
      )}
      <Block title="Add to foundation" flow={f.base}>
        <label className="field"><span>THRU</span><input value={add} onChange={(e) => setAdd(e.target.value)} placeholder="0.0" inputMode="decimal" autoComplete="off" /></label>
        <button type="button" className="go ghost" disabled={!addRaw || !!addBlock || f.busy} onClick={() => addRaw && run(f.keys.base, foundationPlan(piece.id, addRaw))}>
          <span>Add {addRaw ? `${thru(addRaw)} THRU` : ""}</span>
        </button>
        {addBlock && <p className="why">{addBlock}</p>}
      </Block>
      {mine && (
        <Block title="Demolish" flow={f.gone}>
          <dl className="facts small">
            <div><dt>Foundation</dt><dd>{thru(piece.foundation)} THRU</dd></div>
            <div><dt>You receive</dt><dd>{thru(piece.foundation - fee)} THRU</dd></div>
            <div><dt>Building</dt><dd>Gone for good</dd></div>
          </dl>
          <HoldButton onConfirm={() => run(f.keys.gone, demolishPlan(piece.id))} disabled={f.busy}>Hold to demolish No. {piece.id}</HoldButton>
        </Block>
      )}
    </div>
  );
}
