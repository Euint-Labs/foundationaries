import { useEffect, useMemo, useState } from "react";
import { accountsPlan, poolPlan, quote, readMarket, recentPoolTxs, stagePlan, swapPlan, wrapPlan, SLIPPAGE_BPS } from "./fnd";
import type { Market, PoolTx } from "./fnd";
import type { TxPlan } from "./tx";
import { amount, brief, count, parseAmount, thru } from "./format";
import { live, showFlow, useFlow } from "./flows";
import { useChain } from "./state";
import { useTx } from "./tx";
import { useWallet } from "./wallet";
import { TxRail } from "./txflow";
import { addressUrl, txUrl } from "./config";
import { short } from "./bytes";

type Step = { name: string; plan: (wallet: string) => Promise<TxPlan | null>; optional?: boolean };
const pct = (a: bigint, b: bigint, d = 1) => (b ? (Number((a * 10000n) / b) / 100).toFixed(d) : "0");

function Bar({ parts, total }: { parts: Array<[string, bigint, string]>; total: bigint }) {
  return (
    <div className="supply">
      <div className="bar-track">{parts.map(([k, v, c]) => (v > 0n ? <i key={k} style={{ flexGrow: Number((v * 100000n) / (total || 1n)), background: c }} title={k} /> : null))}</div>
      <ul>{parts.map(([k, v, c]) => <li key={k}><i style={{ background: c }} /><span>{k}</span><b>{brief(v)}</b><em>{pct(v, total)}%</em></li>)}</ul>
    </div>
  );
}

export function Market() {
  const { coll, balance, holdings } = useChain();
  const { address, connect, status } = useWallet();
  const { run } = useTx();
  const flow = useFlow("fnd");
  const settle = useFlow("settle");
  const [market, setMarket] = useState<Market | null>(null);
  const [marketErr, setMarketErr] = useState("");
  const [txs, setTxs] = useState<PoolTx[]>([]);
  const [input, setInput] = useState("");
  const [steps, setSteps] = useState<Step[]>([]);
  useEffect(() => showFlow("fnd"), []);
  useEffect(() => showFlow("settle"), []);

  useEffect(() => {
    if (!coll) return;
    let on = true;
    readMarket(coll).then((m) => { if (!on) return; setMarket(m); setMarketErr(""); if (m) recentPoolTxs(m.pool.address, 12).then((t) => on && setTxs(t)); }).catch((e) => { if (on) setMarketErr(e instanceof Error ? e.message : String(e)); });
    return () => { on = false; };
  }, [coll]);

  const amt = parseAmount(input);
  const out = market && amt ? quote(market.pool, amt) : 0n;
  const min = out - (out * SLIPPAGE_BPS) / 10000n;
  const spot = market && market.pool.fnd ? (market.pool.wthru * 10n ** 9n) / market.pool.fnd : 0n;
  const impact = market && amt && out && spot ? 1 - Number((out * spot) / 10n ** 9n) / Number(amt) : 0;
  const blocker = !amt ? "" : balance != null && amt > balance ? `This wallet has ${thru(balance)} THRU` : !out ? "Too small for the pool" : "";
  const busy = live(flow) || live(settle);

  const plan = useMemo(() => {
    const s: Step[] = [];
    if (coll && coll.liquidityPending > 0n) s.push({ name: "Stage", plan: async () => stagePlan(), optional: true }, { name: "Pool", plan: async () => poolPlan(), optional: true });
    if (!holdings || holdings.fnd == null || holdings.wthru == null) s.push({ name: "Accounts", plan: accountsPlan });
    if (amt) s.push({ name: "Wrap", plan: wrapPlan(amt) }, { name: "Swap", plan: swapPlan(amt) });
    return s;
  }, [coll, holdings, amt]);

  const go = async () => {
    const seq = plan;
    setSteps(seq);
    const total = seq.length + 1;
    for (let i = 0; i < seq.length; i++) {
      const r = await run("fnd", seq[i].plan, { at: i, last: i === seq.length - 1, total });
      if (!r && !seq[i].optional) return;
    }
  };
  const settleNow = async () => {
    const r = await run("settle", async () => stagePlan(), { at: 0, last: false, total: 3 });
    if (r !== false) await run("settle", async () => poolPlan(), { at: 1, last: true, total: 3 });
  };

  const railSteps = flow ? [...steps.map((s) => s.name), "Done"] : [...plan.map((s) => s.name), "Done"];
  const m = market;
  const holders = m ? m.minted - m.pool.fnd - m.stagedFnd : 0n;
  const unreleased = m ? m.supply - m.released - m.pending : 0n;

  return (
    <main className="page fnd">
      <div className="fnd-head">
        <div>
          <p className="kicker">$FND</p>
          <h1 className="price">{spot ? thru(spot) : "–"}<small>THRU per FND</small></h1>
        </div>
        <div className="ledger">
          <p><b>{m ? brief(m.pool.fnd) : "–"}</b><small>FND in pool</small></p>
          <p><b>{m ? brief(m.pool.wthru) : "–"}</b><small>wTHRU in pool</small></p>
          <p><b>{m ? brief(m.burned) : "–"}</b><small>FND burned by floors</small></p>
          <p><b>{holdings?.fnd != null ? brief(holdings.fnd) : "0"}</b><small>your FND</small></p>
        </div>
      </div>

      <div className="fnd-grid">
        <section className="swap">
          <h2 className="sec">Get FND</h2>
          <label className="field big"><span>Pay THRU</span><input value={input} onChange={(e) => setInput(e.target.value)} placeholder="0.0" inputMode="decimal" autoComplete="off" disabled={busy} /></label>
          <dl className="facts">
            <div><dt>You get about</dt><dd>{out ? `${amount(out)} FND` : "–"}</dd></div>
            <div><dt>At least</dt><dd>{out ? `${amount(min)} FND` : "–"}</dd></div>
            <div><dt>Price impact</dt><dd>{out ? `${(impact * 100).toFixed(2)}%` : "–"}</dd></div>
            <div><dt>Pool fee</dt><dd>{m ? `${(m.pool.feeBps / 100).toFixed(2)}%` : "–"}</dd></div>
            <div><dt>Wallet</dt><dd>{balance != null ? `${thru(balance)} THRU` : "–"}</dd></div>
          </dl>
          <TxRail steps={railSteps} flow={flow} />
          {!address ? (
            <button type="button" className="go" disabled={status === "connecting"} onClick={() => connect()}><span>Connect a wallet</span></button>
          ) : (
            <>
              <button type="button" className="go" disabled={!amt || !!blocker || busy} onClick={go}>
                <span>{out ? `Get ${brief(out)} FND` : "Get FND"}</span><em>{plan.length} {plan.length === 1 ? "signature" : "signatures"}</em>
              </button>
              {blocker && <p className="why">{blocker}</p>}
            </>
          )}
        </section>

        <section className="supply-sec">
          <h2 className="sec">Supply</h2>
          {m ? (
            <>
              <Bar total={m.supply} parts={[
                ["Burned by floors", m.burned, "var(--ink)"],
                ["Held by people", holders > 0n ? holders : 0n, "var(--terra)"],
                ["In the pool", m.pool.fnd, "var(--sea)"],
                ["Staged for the pool", m.stagedFnd, "var(--ochre)"],
                ["Earned by mints, waiting", m.pending, "var(--shutter)"],
                ["Not released", unreleased > 0n ? unreleased : 0n, "var(--rule2)"],
              ]} />
              <dl className="facts">
                <div><dt>Fixed supply</dt><dd>{amount(m.supply)} FND</dd></div>
                <div><dt>Released per mint</dt><dd>{amount(m.perMint)} FND</dd></div>
                <div><dt>Released so far</dt><dd>{amount(m.released)} FND</dd></div>
                <div><dt>Exists now</dt><dd>{amount(m.minted)} FND</dd></div>
                <div><dt>A floor burns</dt><dd>{coll ? `${amount(coll.burnBase)} + ${amount(coll.burnStep)} × floors below it` : "–"}</dd></div>
              </dl>
            </>
          ) : <p className={`empty${marketErr ? " bad" : ""}`}>{marketErr || "Reading the market"}</p>}

          <h2 className="sec">Pool</h2>
          {m && (
            <dl className="facts">
              <div><dt>Pair</dt><dd>FND / wTHRU</dd></div>
              <div><dt>Reserves</dt><dd>{brief(m.pool.fnd)} FND · {thru(m.pool.wthru)} wTHRU</dd></div>
              <div><dt>Swap fee</dt><dd>{(m.pool.feeBps / 100).toFixed(2)}%, to liquidity</dd></div>
              <div><dt>LP held by the program</dt><dd>{pct(m.lpHeld, m.lpSupply)}% · never withdrawn</dd></div>
              <div><dt>Mint THRU waiting</dt><dd>{thru(m.liquidityPending)} THRU</dd></div>
              <div><dt>Staged</dt><dd>{brief(m.stagedFnd)} FND · {thru(m.stagedWthru)} wTHRU</dd></div>
              <div><dt>Pool account</dt><dd><a href={addressUrl(m.pool.address)} target="_blank" rel="noreferrer">{short(m.pool.address)}</a></dd></div>
            </dl>
          )}
          {m && address && (m.liquidityPending > 0n || m.stagedFnd > 0n) && (
            <div className="settle">
              <TxRail steps={["Stage", "Pool", "Done"]} flow={settle} />
              <button type="button" className="go ghost" disabled={busy} onClick={settleNow}><span>Settle the pool</span><em>2 signatures</em></button>
            </div>
          )}

          <h2 className="sec">Pool activity</h2>
          {txs.length ? (
            <ol className="activity">{txs.map((t) => <li key={t.signature}><a href={txUrl(t.signature)} target="_blank" rel="noreferrer">{short(t.signature)}</a><span>slot {count(Number(t.slot))}</span><em className={t.ok ? "" : "bad"}>{t.ok ? "ok" : "failed"}</em></li>)}</ol>
          ) : <p className="empty">No recent activity read</p>}
        </section>
      </div>
    </main>
  );
}
