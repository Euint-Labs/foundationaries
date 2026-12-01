import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { client, pieceAddress, readCollection } from "./chain";
import { cat, le } from "./bytes";
import { count, thru } from "./format";
import { live, setFlow, showFlow, useFlow } from "./flows";
import { useChain } from "./state";
import { useTx } from "./tx";
import type { TxPlan } from "./tx";
import { useWallet } from "./wallet";
import { renderWorld } from "./art/world";
import type { World } from "./art/world";
import { WorldView } from "./city/WorldView";
import { TxRail } from "./txflow";

const STEPS = ["Deed", "Passkey", "Laying", "Recorded"];

async function plotPlan(wallet: string): Promise<TxPlan> {
  const c = await readCollection();
  const id = c.minted + 1;
  const P = await pieceAddress(id);
  const proof = (await client.proofs.generate({ address: P, proofType: 1 as never })).proof;
  return {
    review: `Take plot ${id}`,
    rw: [c.address, P, c.dev],
    stateUnits: 1,
    data: (idx) => cat(le(1, 4), le(idx(c.address), 2), le(idx(P), 2), le(idx(wallet), 2), le(idx(c.dev), 2), le(proof.length, 4), proof),
    pending: `Laying the first floor of No. ${id}`,
    done: `Plot ${id} is yours`,
    meta: { id },
  };
}

export function Plot() {
  const { coll, pieces, balance, error } = useChain();
  const { address, connect, status } = useWallet();
  const { run } = useTx();
  const flow = useFlow("plot");
  const [world, setWorld] = useState<World | null>(null);
  useEffect(() => showFlow("plot"), []);
  useEffect(() => {
    if (!pieces.length) return;
    let on = true;
    renderWorld(pieces, "chain").then((w) => { if (on) setWorld(w); });
    return () => { on = false; };
  }, [pieces]);

  const flowId = flow && flow.phase !== "fail" && flow.data.id ? Number(flow.data.id) : null;
  const done = flow?.phase === "done";
  const next = flowId ?? (coll ? coll.minted + 1 : null);
  const left = coll ? coll.edition - coll.minted : 0;
  const price = coll?.price ?? 0n;
  const foundation = coll ? (price * BigInt(coll.foundationBps)) / 10000n : 0n;
  const blocker = !coll ? "" : coll.paused ? "Minting is paused" : left <= 0 ? "Every plot is taken" : balance != null && balance < price ? `Not enough THRU. This wallet has ${thru(balance)}` : "";
  const busy = live(flow);
  const built = done && flowId != null && pieces.some((p) => p.id === flowId);

  return (
    <main className="plot">
      <div className="plot-map">
        <WorldView world={world} focus={next != null ? next - 1 : null} focusZoom={1.7} mark={built ? null : next} selected={built ? flowId : null} reveal={built ? flowId! - 1 : null} />
        {!world && <p className="loading">Surveying the town</p>}
      </div>
      <section className="deed">
        <p className="kicker">Plot</p>
        <h1>{next ?? "–"}</h1>
        <dl className="facts">
          <div><dt>Price</dt><dd>{coll ? `${thru(price)} THRU` : "–"}</dd></div>
          <div><dt>Foundation</dt><dd>{coll ? `${thru(foundation)} THRU` : "–"}</dd></div>
          <div><dt>First floor</dt><dd>Your passkey</dd></div>
          <div><dt>Plots left</dt><dd>{coll ? `${count(left)}` : "–"}<span>/{coll ? count(coll.edition) : "–"}</span></dd></div>
        </dl>
        <TxRail steps={STEPS} flow={flow} />
        {done ? (
          <div className="acts">
            <Link className="go" to={`/piece/${flowId}`}><span>See No. {flowId} in the town</span></Link>
            <button type="button" className="quiet" onClick={() => setFlow("plot", null)}>Take another plot</button>
          </div>
        ) : !address ? (
          <div className="acts">
            <button type="button" className="go" disabled={status === "connecting"} onClick={() => connect()}><span>Connect a wallet</span></button>
          </div>
        ) : (
          <div className="acts">
            <button type="button" className="go" disabled={!coll || busy || !!blocker} onClick={() => run("plot", plotPlan)}>
              <span>Take plot {next}</span><em>{thru(price)} THRU</em>
            </button>
            {blocker && <p className="why">{blocker}</p>}
          </div>
        )}
        {error && <p className="why bad">{error}</p>}
      </section>
    </main>
  );
}
