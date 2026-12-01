import { useEffect, useState } from "react";
import { Link } from "react-router-dom";
import { PieceActions } from "./PieceActions";
import type { Piece } from "./chain";
import { PieceArt } from "./art/PieceArt";
import { brief, count, thru } from "./format";
import { useChain } from "./state";
import { useWallet } from "./wallet";

const stateOf = (p: Piece, me: string) => (p.floors.some((f) => f.signer === me) ? (p.guestsClosed ? "Closed to guests" : "Open to guests") : "Your floor is waiting");

function Card({ p, me, onOpen }: { p: Piece; me: string; onOpen: (id: number) => void }) {
  return (
    <button type="button" className="card" onClick={() => onOpen(p.id)}>
      <div className="card-art"><PieceArt piece={p} mode="frame" /></div>
      <div className="card-meta">
        <b>No. {p.id}</b>
        <span>{p.floors.length} {p.floors.length === 1 ? "floor" : "floors"}</span>
      </div>
      <small>{stateOf(p, me)}</small>
    </button>
  );
}

function Manage({ p, onClose }: { p: Piece; onClose: () => void }) {
  useEffect(() => {
    const esc = (e: KeyboardEvent) => { if (e.key === "Escape") onClose(); };
    document.addEventListener("keydown", esc);
    return () => document.removeEventListener("keydown", esc);
  }, [onClose]);
  return (
    <>
      <div className="scrim" onClick={onClose} aria-hidden="true" />
      <section className="inspector manage" role="dialog" aria-modal="true" aria-label={`No. ${p.id}`}>
        <header>
          <h2><small>No.</small>{p.id}</h2>
          <button type="button" className="x" onClick={onClose} aria-label="Close">×</button>
        </header>
        <PieceActions piece={p} />
        <div className="elev"><PieceArt piece={p} mode="full" /></div>
        <Link className="quiet" to={`/piece/${p.id}`}>See No. {p.id} in the town</Link>
      </section>
    </>
  );
}

export function Yours() {
  const { address, connect, status } = useWallet();
  const { pieces, balance, holdings } = useChain();
  const [open, setOpen] = useState<number | null>(null);
  if (!address) {
    return (
      <main className="page narrow">
        <h1 className="page-title">Yours</h1>
        <button type="button" className="go solo" disabled={status === "connecting"} onClick={() => connect()}><span>Connect a wallet</span></button>
      </main>
    );
  }
  const held = pieces.filter((p) => p.live && p.owner === address);
  const waiting = held.filter((p) => !p.floors.some((f) => f.signer === address));
  const built = pieces.filter((p) => p.floors.some((f) => f.signer === address) && p.owner !== address);
  const laid = pieces.reduce((a, p) => a + p.floors.filter((f) => f.signer === address).length, 0);

  return (
    <main className="page">
      <h1 className="page-title">Yours</h1>
      <div className="ledger">
        <p><b>{count(held.length)}</b><small>buildings held</small></p>
        <p><b>{count(laid)}</b><small>floors laid</small></p>
        <p><b>{holdings?.fnd != null ? brief(holdings.fnd) : "0"}</b><small>FND</small></p>
        <p><b>{balance != null ? thru(balance) : "–"}</b><small>THRU</small></p>
      </div>
      {waiting.length > 0 && (
        <section>
          <h2 className="sec">Waiting for your floor</h2>
          <div className="cards">{waiting.map((p) => <Card key={p.id} p={p} me={address} onOpen={setOpen} />)}</div>
        </section>
      )}
      <section>
        <h2 className="sec">Held</h2>
        {held.length ? <div className="cards">{held.map((p) => <Card key={p.id} p={p} me={address} onOpen={setOpen} />)}</div> : <p className="empty">No buildings in this wallet. <Link to="/plot">Take a plot</Link></p>}
      </section>
      {built.length > 0 && (
        <section>
          <h2 className="sec">Built on</h2>
          <div className="cards">{built.map((p) => <Card key={p.id} p={p} me={address} onOpen={setOpen} />)}</div>
        </section>
      )}
      {open != null && pieces.find((p) => p.id === open) && <Manage p={pieces.find((p) => p.id === open)!} onClose={() => setOpen(null)} />}
    </main>
  );
}
