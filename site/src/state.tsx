import { createContext, useCallback, useContext, useEffect, useRef, useState } from "react";
import type { ReactNode } from "react";
import { balanceOf, client, readCollection, readPieces } from "./chain";
import { Filter, FilterParamValue } from "@thru/sdk";
import { PROGRAM } from "./config";
import { bytesOf } from "./bytes";
import type { Collection, Piece } from "./chain";
import { useWallet } from "./wallet";
import { readHoldings } from "./fnd";
import type { Holdings } from "./fnd";

interface ChainState { coll: Collection | null; pieces: Piece[]; balance: bigint | null; holdings: Holdings | null; error: string; refresh: () => Promise<void> }
const Ctx = createContext<ChainState | null>(null);

export function ChainProvider({ children }: { children: ReactNode }) {
  const { address } = useWallet();
  const [coll, setColl] = useState<Collection | null>(null);
  const [pieces, setPieces] = useState<Piece[]>([]);
  const [balance, setBalance] = useState<bigint | null>(null);
  const [holdings, setHoldings] = useState<Holdings | null>(null);
  const [error, setError] = useState("");
  const who = useRef(address);
  who.current = address;

  const inflight = useRef<Promise<void> | null>(null);
  const refresh = useCallback(() => (inflight.current ??= (async () => {
    try {
      const c = await readCollection();
      const ps = await readPieces(c.minted);
      const b = who.current ? await balanceOf(who.current) : null;
      const h = who.current ? await readHoldings(who.current, c) : null;
      setColl(c); setPieces(ps); setBalance(b); setHoldings(h); setError("");
    } catch (e) {
      setError(e instanceof Error ? e.message : String(e));
    } finally {
      inflight.current = null;
    }
  })()), []);

  useEffect(() => { refresh(); }, [refresh, address]);
  useEffect(() => {
    const ac = new AbortController();
    let timer: ReturnType<typeof setTimeout> | undefined;
    (async () => {
      try {
        const filter = new Filter({ expression: "event.program.value == params.address", params: { address: FilterParamValue.bytes(bytesOf(PROGRAM)) } });
        for await (const _ of client.events.stream({ filter, signal: ac.signal })) {
          clearTimeout(timer);
          timer = setTimeout(() => { refresh(); }, 1200);
        }
      } catch {
        return;
      }
    })();
    return () => { ac.abort(); clearTimeout(timer); };
  }, [refresh]);
  useEffect(() => {
    const on = () => { if (document.visibilityState === "visible") refresh(); };
    document.addEventListener("visibilitychange", on);
    return () => document.removeEventListener("visibilitychange", on);
  }, [refresh]);

  return <Ctx.Provider value={{ coll, pieces, balance, holdings, error, refresh }}>{children}</Ctx.Provider>;
}

export function useChain() {
  const c = useContext(Ctx);
  if (!c) throw new Error("ChainProvider missing");
  return c;
}
