import { createContext, useCallback, useContext, useRef } from "react";
import type { ReactNode } from "react";
import { Signature, Transaction } from "@thru/sdk";
import { PASSKEY_MANAGER, PROGRAM, TRACK_MS } from "./config";
import { addrOf, b64, sortKeys, unb64 } from "./bytes";
import { setFlow } from "./flows";
import { sdk, useWallet, walletText } from "./wallet";
import { useChain } from "./state";

export interface TxPlan {
  program?: string;
  review: string;
  rw: string[];
  ro?: string[];
  stateUnits?: number;
  data: (idx: (address: string) => number) => Uint8Array | Promise<Uint8Array>;
  pending: string;
  done: string;
  meta?: Record<string, unknown>;
}

const PROGRAM_TEXT: Record<number, string> = {
  0x5004: "The piece changed while you were signing. Try again.",
  0x5006: "This piece is no longer in your wallet",
  0x5007: "Minting is paused right now",
  0x5008: "Someone took the last piece while you were signing",
  0x500a: "Floors need a passkey signature",
  0x500b: "This piece is not waiting for a floor",
  0x500c: "You already laid a floor on this piece",
  0x500d: "This piece has all its floors",
  0x500f: "The wallet paid from a different account. Nothing was taken.",
  0x5010: "This piece was demolished",
  0x5011: "There is nothing to add right now",
  0x5012: "FND is not live yet",
  0x5013: "The pool is settling another deposit. Try again in a moment.",
  0x5014: "An account in this transaction is not the right one. Nothing was taken.",
  0x5015: "Your next floor here opens when the cooldown ends",
  0x5016: "The holder has closed this building to guest floors",
};
const VM_TEXT: Record<number, string> = { [-38]: "Not enough THRU in this wallet" };

class Stop extends Error {}
const chainText = (vm: number, user: bigint) => {
  const u = Number(user);
  if (u && PROGRAM_TEXT[u]) return PROGRAM_TEXT[u];
  if (VM_TEXT[vm]) return VM_TEXT[vm];
  return u ? `The chain rejected it (code 0x${u.toString(16)})` : `The chain rejected it (vm ${vm})`;
};

const carries = (outer: Uint8Array, ix: Uint8Array) => {
  for (let i = 0; i + ix.length <= outer.length; i++) {
    let m = true;
    for (let j = 0; j < ix.length && m; j++) m = outer[i + j] === ix[j];
    if (m) return true;
  }
  return false;
};


export interface RunAt { at: number; last: boolean; total: number }
type Run = (flow: string, plan: (wallet: string) => Promise<TxPlan | null>, at?: RunAt) => Promise<string | false>;
const Ctx = createContext<{ run: Run } | null>(null);

export function TxProvider({ children }: { children: ReactNode }) {
  const { address, connect } = useWallet();
  const { refresh } = useChain();
  const busy = useRef(false);

  const run = useCallback<Run>(async (flow, plan, at) => {
    let wallet = address;
    if (!wallet) { wallet = await connect(); if (!wallet) return false; }
    if (busy.current) { setFlow(flow, { phase: "fail", message: "Another transaction is still open. Finish it first." }); return false; }
    busy.current = true;
    const sStep = at ? at.at : 1, pStep = at ? at.at : 2, dStep = at ? at.total - 1 : 3;
    if (!at || at.at === 0) setFlow(flow, null);
    setFlow(flow, { phase: "sign", step: sStep, message: "Preparing", hash: undefined });
    let sent = false;
    try {
      const s = await plan(wallet);
      if (!s) { setFlow(flow, at && !at.last ? { phase: "pending", step: at.at + 1, message: "" } : { phase: "done", step: dStep, message: "" }); return "skip"; }
      setFlow(flow, { data: s.meta ?? {} });
      const ctx = await sdk.thru.getSigningContext();
      const payer = ctx.feePayerPublicKey;
      const rw = sortKeys([...s.rw, wallet].filter((k) => k !== payer));
      const program = s.program ?? PROGRAM;
      const ro = sortKeys([program, ...(s.ro ?? [])].filter((k) => k !== payer && !rw.includes(k)));
      const order = [payer, PASSKEY_MANAGER, ...rw, ...ro];
      const pos = new Map(order.map((a, i) => [a, i]));
      const idx = (a: string) => { const i = pos.get(a); if (i === undefined) throw new Stop("This transaction is missing an account. Nothing was sent."); return i; };
      const ix = await s.data(idx);
      setFlow(flow, { message: "Waiting for your passkey" });
      const signed = await sdk.thru.signTransaction({
        walletAddress: wallet, programAddress: program, instructionData: b64(ix),
        readWriteAddresses: s.rw, readOnlyAddresses: s.ro ?? [], stateUnits: s.stateUnits,
        review: { appName: "Foundationaries", programAddress: program, instruction: s.review },
      });
      const raw = unb64(signed);
      const tx = Transaction.fromWire(raw);
      const actual = [tx.feePayer, tx.program, ...tx.readWriteAccounts, ...tx.readOnlyAccounts].map((k) => addrOf(k.toBytes()));
      if (actual.length !== order.length || actual.some((a, i) => a !== order[i]) || !carries(tx.instructionData ?? new Uint8Array(), ix)) throw new Stop("The wallet built a different transaction. Nothing was sent.");
      setFlow(flow, { phase: "pending", step: pStep, message: s.pending });
      sent = true;
      let hash = "";
      let result: { vmError: number; userErrorCode: bigint } | undefined;
      for await (const u of sdk.getThru().transactions.sendAndTrack(raw, { timeoutMs: TRACK_MS })) {
        if (u.signature && !hash) { hash = Signature.from(u.signature.value).toThruFmt(); setFlow(flow, { hash }); }
        if (u.executionResult) result = u.executionResult;
      }
      if (!result) throw new Stop("Not confirmed yet. It may still land, check the transaction before trying again.");
      if (result.vmError !== 0 || result.userErrorCode !== 0n) throw new Stop(chainText(result.vmError, result.userErrorCode));
      await refresh();
      setFlow(flow, at && !at.last ? { phase: "pending", step: at.at + 1, message: s.done } : { phase: "done", step: dStep, message: s.done });
      return hash;
    } catch (e) {
      const message = e instanceof Stop ? e.message : sent ? "The connection dropped while waiting. It may still land, check the transaction." : walletText(e);
      setFlow(flow, { phase: "fail", message });
      return false;
    } finally {
      busy.current = false;
    }
  }, [address, connect, refresh]);

  return <Ctx.Provider value={{ run }}>{children}</Ctx.Provider>;
}

export function useTx() {
  const c = useContext(Ctx);
  if (!c) throw new Error("TxProvider missing");
  return c;
}
