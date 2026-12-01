import { readCollection, readPiece } from "./chain";
import { bytesOf, cat, le } from "./bytes";
import { TOKEN, userAccount } from "./fnd";
import type { TxPlan } from "./tx";

export const burnFor = (floors: number, base: bigint, step: bigint) => base + step * BigInt(floors);

export const handPlan = (id: number, to: string) => async (): Promise<TxPlan> => {
  const c = await readCollection();
  const p = await readPiece(id);
  if (!p) throw new Error("This piece is not readable right now");
  return {
    review: `Hand No. ${id} to ${to.slice(0, 8)}`,
    rw: [p.address],
    ro: [c.address],
    data: (idx) => cat(le(2, 4), le(idx(c.address), 2), le(idx(p.address), 2), bytesOf(to)),
    pending: `Handing No. ${id} on`,
    done: `No. ${id} is with ${to.slice(0, 6)}…${to.slice(-4)}`,
  };
};

export const signPlan = (id: number) => async (wallet: string): Promise<TxPlan> => {
  const c = await readCollection();
  const p = await readPiece(id);
  if (!p) throw new Error("This piece is not readable right now");
  const n = p.floors.length + 1;
  const fndAcc = c.fnd ? userAccount(wallet, c.fnd.mint) : wallet;
  return {
    review: `Lay floor ${n} on No. ${id}${p.owner === wallet ? "" : c.growth ? `, ${c.growth.guestFee} raw THRU to its foundation` : ""}`,
    rw: c.fnd ? [p.address, fndAcc, c.fnd.mint] : [p.address],
    ro: c.fnd ? [c.address, TOKEN] : [c.address],
    stateUnits: 1,
    data: (idx) => cat(le(3, 4), le(idx(c.address), 2), le(idx(p.address), 2), le(idx(wallet), 2), le(idx(fndAcc), 2)),
    pending: `Laying floor ${n}`,
    done: `Floor ${n} is yours`,
    meta: { floor: n },
  };
};

export const foundationPlan = (id: number, amount: bigint) => async (wallet: string): Promise<TxPlan> => {
  const c = await readCollection();
  const p = await readPiece(id);
  if (!p) throw new Error("This piece is not readable right now");
  return {
    review: `Add to the foundation of No. ${id}`,
    rw: [p.address],
    ro: [c.address],
    data: (idx) => cat(le(4, 4), le(idx(c.address), 2), le(idx(p.address), 2), le(idx(wallet), 2), le(0, 2), le(amount, 8)),
    pending: "Adding to the foundation",
    done: "Foundation added",
  };
};

export const demolishPlan = (id: number) => async (wallet: string): Promise<TxPlan> => {
  const c = await readCollection();
  const p = await readPiece(id);
  if (!p) throw new Error("This piece is not readable right now");
  return {
    review: `Demolish No. ${id}`,
    rw: [p.address, c.dev],
    ro: [c.address],
    data: (idx) => cat(le(5, 4), le(idx(c.address), 2), le(idx(p.address), 2), le(idx(wallet), 2), le(idx(c.dev), 2)),
    pending: `Demolishing No. ${id}`,
    done: `No. ${id} is gone. Its foundation is in your wallet.`,
  };
};

export const guestsPlan = (id: number, closed: boolean) => async (): Promise<TxPlan> => {
  const c = await readCollection();
  const p = await readPiece(id);
  if (!p) throw new Error("This piece is not readable right now");
  return {
    review: `${closed ? "Close" : "Open"} No. ${id} to guest floors`,
    rw: [p.address],
    ro: [c.address],
    data: (idx) => cat(le(12, 4), le(idx(c.address), 2), le(idx(p.address), 2), new Uint8Array([closed ? 1 : 0, 0, 0, 0])),
    pending: closed ? "Closing to guests" : "Opening to guests",
    done: closed ? "Only you can build here now" : "Open to guest floors",
  };
};
