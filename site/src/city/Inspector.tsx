
import type { Piece } from "../chain";
import { addressUrl } from "../config";
import { hex, short } from "../bytes";
import { count, thru } from "../format";
import { useWallet } from "../wallet";
import { useChain } from "../state";
import { PieceArt } from "../art/PieceArt";
import { PHASE_NAMES } from "../art/world";
import { PieceActions } from "../PieceActions";

const PHASE_BY_HOUR = (h: number) => (h >= 5 && h <= 7 ? 1 : h >= 8 && h <= 16 ? 0 : h >= 17 && h <= 19 ? 2 : 3);
const sign = (n: number) => (n > 0 ? `+${n}` : `${n}`);

export function Inspector({ piece, inkOf, onClose }: { piece: Piece; inkOf: Map<string, string>; onClose: () => void }) {
  const { address } = useWallet();
  const { coll } = useChain();
  const last = piece.floors[piece.floors.length - 1];
  const mine = !!address && piece.owner === address;
  return (
    <section className="inspector" aria-label={`No. ${piece.id}`} onPointerDown={(e) => e.stopPropagation()}>
      <header>
        <h2><small>No.</small>{piece.id}</h2>
        <button type="button" className="x" onClick={onClose} aria-label="Close">×</button>
      </header>
      {mine && <PieceActions piece={piece} />}
      <div className="elev">
        <PieceArt piece={piece} mode="full" />
      </div>
      <dl className="facts">
        <div><dt>Holder</dt><dd><a href={addressUrl(piece.owner)} target="_blank" rel="noreferrer">{short(piece.owner)}</a>{mine && <em>you</em>}</dd></div>
        <div><dt>Floors</dt><dd>{piece.floors.length}<span>/{coll?.maxFloors ?? 64}</span></dd></div>
        <div><dt>Foundation</dt><dd>{thru(piece.foundation)} THRU</dd></div>
        <div><dt>Light</dt><dd>{last ? `${PHASE_NAMES[PHASE_BY_HOUR(last.hour)]} · ${String(last.hour).padStart(2, "0")}:00 UTC` : "-"}</dd></div>
        <div><dt>State</dt><dd>{!piece.live ? "Demolished" : piece.signable ? "Waiting for a floor" : "Settled"}</dd></div>
        <div><dt>Minted at slot</dt><dd>{count(Number(piece.mintedSlot))}</dd></div>
      </dl>
      {!mine && <PieceActions piece={piece} />}
      <h3>Floors</h3>
      <ol className="deeds" reversed>
        {[...piece.floors].reverse().map((f, r) => {
          const n = piece.floors.length - r;
          return (
            <li key={n}>
              <b>{String(n).padStart(2, "0")}</b>
              <a href={addressUrl(f.signer)} target="_blank" rel="noreferrer">{short(f.signer)}</a>
              <span className="prod"><i style={{ background: inkOf.get(hex(f.producer)) ?? "var(--mut)" }} />{hex(f.producer).slice(0, 8)}</span>
              <span>{String(f.hour).padStart(2, "0")}:00</span>
              <span className="geo">x {sign(f.x)} · w {f.w} · lean {sign(f.dx)}</span>
            </li>
          );
        })}
      </ol>
    </section>
  );
}
