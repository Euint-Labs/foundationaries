import * as amm from "@thru/programs/amm";
import * as token from "@thru/programs/token";
import { MULTICALL_PROGRAM_ADDRESS, buildMulticallInstruction } from "@thru/sdk/programs/multicall";
import { PageRequest, Pubkey, Signature } from "@thru/sdk";
import { client, readAccount, readAccounts, readCollection } from "./chain";
import type { Collection } from "./chain";
import { PASSKEY_MANAGER } from "./config";
import { bytesOf, cat, le } from "./bytes";
import type { TxPlan } from "./tx";

export const TOKEN = "taTOKEN7TE2HRGzqz7EjLibc6ieCwuXys5Bhb2-Sq8ZZ_1";
export const WTHRU = "taWTHRUThPRK79mTeD-1Bt0eODfqzkkO2jbYE8vvIndjE6";
export const WTHRU_MINT = "tafHKrDiuT82jF-aWYs5t1HLIoLiNeduKAfUEm2cNORmd2";
export const WTHRU_VAULT = "tavJCZVMaqKvAa-9F0vpwZeb0udajFHeK2o-UhWU1BXVnR";
export const AMM = amm.AMM_PROGRAM_ADDRESS;
export const FND_DECIMALS = 9;
export const SLIPPAGE_BPS = 100n;

const ZERO_SEED = new Uint8Array(32);
const ctx = (idx: (a: string) => number) => ({ getAccountIndex: (pk: Uint8Array | string) => idx(typeof pk === "string" ? pk : Pubkey.from(pk).toThruFmt()) });

export const userAccount = (owner: string, mint: string) => token.deriveTokenAccountAddress(client, owner, mint, TOKEN, ZERO_SEED).address;

export const tokenAmount = (d: Uint8Array | undefined) => (d && d.length >= 73 ? new DataView(d.buffer, d.byteOffset, d.byteLength).getBigUint64(65, true) : 0n);

export interface Pool { address: string; fndVault: string; thruVault: string; vaultOne: string; vaultTwo: string; lpMint: string; feeBps: number; fnd: bigint; wthru: bigint }

export async function readPool(c: Collection): Promise<Pool | null> {
  if (!c.fnd) return null;
  const a = await readAccount(c.fnd.pool);
  if (!a || !a.data.length) return null;
  const m = amm.parseAmmPoolMetadata(a.data);
  const fndOne = m.mintOne === c.fnd.mint;
  const [one, two] = await Promise.all([readAccount(m.vaultOne), readAccount(m.vaultTwo)]);
  const r1 = tokenAmount(one?.data), r2 = tokenAmount(two?.data);
  return { address: c.fnd.pool, vaultOne: m.vaultOne, vaultTwo: m.vaultTwo, fndVault: fndOne ? m.vaultOne : m.vaultTwo, thruVault: fndOne ? m.vaultTwo : m.vaultOne, lpMint: m.lpMint, feeBps: m.swapFeeBps, fnd: fndOne ? r1 : r2, wthru: fndOne ? r2 : r1 };
}

export interface Holdings { fndAccount: string; wthruAccount: string; fnd: bigint | null; wthru: bigint | null }

export async function readHoldings(owner: string, c: Collection): Promise<Holdings | null> {
  if (!c.fnd) return null;
  const fndAccount = userAccount(owner, c.fnd.mint), wthruAccount = userAccount(owner, WTHRU_MINT);
  const [f, w] = await Promise.all([readAccount(fndAccount), readAccount(wthruAccount)]);
  return { fndAccount, wthruAccount, fnd: f && f.data.length ? tokenAmount(f.data) : null, wthru: w && w.data.length ? tokenAmount(w.data) : null };
}

export const quote = (p: Pool, thruIn: bigint) => (thruIn > 0n && p.wthru && p.fnd ? amm.quoteAmmSwapExactIn({ amountIn: thruIn, reserveIn: p.wthru, reserveOut: p.fnd, swapFeeBps: p.feeBps }).amountOut : 0n);

const proofOf = async (address: string) => (await client.proofs.generate({ address, proofType: 1 as never })).proof;

export const accountsPlan = async (wallet: string): Promise<TxPlan | null> => {
  const c = await readCollection();
  if (!c.fnd) return null;
  const mint = c.fnd.mint;
  const want = [[userAccount(wallet, mint), mint], [userAccount(wallet, WTHRU_MINT), WTHRU_MINT]] as const;
  const missing: Array<[string, string, Uint8Array]> = [];
  for (const [address, m] of want) { const a = await readAccount(address); if (!a || !a.data.length) missing.push([address, m, await proofOf(address)]); }
  if (!missing.length) return null;
  return {
    program: MULTICALL_PROGRAM_ADDRESS,
    review: "Open your FND and wTHRU accounts",
    rw: missing.map(([a]) => a),
    ro: [TOKEN, ...missing.map(([, m]) => m)],
    stateUnits: missing.length,
    data: async (idx) => buildMulticallInstruction(await Promise.all(missing.map(async ([address, m, proof]) => ({
      programIdx: idx(TOKEN),
      instructionData: await token.createInitializeAccountInstruction({ tokenAccountBytes: bytesOf(address), mintAccountBytes: bytesOf(m), ownerAccountBytes: bytesOf(wallet), seedBytes: ZERO_SEED, stateProof: proof })(ctx(idx)),
    })))),
    pending: "Opening your accounts",
    done: "Accounts open",
  };
};

export const wrapPlan = (amount: bigint) => async (wallet: string): Promise<TxPlan> => {
  const dest = userAccount(wallet, WTHRU_MINT);
  return {
    program: MULTICALL_PROGRAM_ADDRESS,
    review: "Wrap THRU into wTHRU",
    rw: [WTHRU_VAULT, WTHRU_MINT, dest],
    ro: [WTHRU, TOKEN],
    data: (idx) => buildMulticallInstruction([
      { programIdx: idx(PASSKEY_MANAGER), instructionData: cat(new Uint8Array([2]), le(idx(wallet), 2), le(idx(WTHRU_VAULT), 2), le(amount, 8)) },
      { programIdx: idx(WTHRU), instructionData: cat(le(1, 4), le(idx(TOKEN), 2), le(idx(WTHRU_VAULT), 2), le(idx(WTHRU_MINT), 2), le(idx(dest), 2)) },
    ]),
    pending: "Wrapping",
    done: "Wrapped",
  };
};

export const swapPlan = (amount: bigint) => async (wallet: string): Promise<TxPlan> => {
  const c = await readCollection();
  const p = c && (await readPool(c));
  if (!c.fnd || !p) throw new Error("The pool is not readable right now");
  const out = quote(p, amount);
  const min = out - (out * SLIPPAGE_BPS) / 10000n;
  const src = userAccount(wallet, WTHRU_MINT), dst = userAccount(wallet, c.fnd.mint);
  return {
    program: AMM,
    review: "Swap wTHRU for FND",
    rw: [p.address, src, dst, p.thruVault, p.fndVault, p.lpMint],
    ro: [TOKEN],
    data: (idx) => amm.createSwapInstruction({
      poolAccountBytes: bytesOf(p.address), userTransferAuthorityBytes: bytesOf(wallet), userInputAccountBytes: bytesOf(src), userOutputAccountBytes: bytesOf(dst),
      vaultInputAccountBytes: bytesOf(p.thruVault), vaultOutputAccountBytes: bytesOf(p.fndVault), lpMintAccountBytes: bytesOf(p.lpMint), tokenProgramAccountBytes: bytesOf(TOKEN), amountIn: amount, minAmountOut: min > 0n ? min : 1n,
    })(ctx(idx)),
    pending: "Swapping",
    done: "FND in your wallet",
  };
};

export const stagePlan = async (): Promise<TxPlan | null> => {
  const c = await readCollection();
  const p = c && (await readPool(c));
  if (!c.fnd || !p || !c.liquidityPending) return null;
  const f = c.fnd;
  return {
    review: "Move pending liquidity toward the pool",
    rw: [c.address, WTHRU_VAULT, WTHRU_MINT, f.mint, f.fndReserve, f.wthruReserve],
    ro: [WTHRU, TOKEN, p.address, p.vaultOne, p.vaultTwo],
    data: (idx) => cat(le(9, 4), ...[c.address, WTHRU, WTHRU_VAULT, WTHRU_MINT, f.mint, f.fndReserve, f.wthruReserve, TOKEN, p.address, p.vaultOne, p.vaultTwo].map((a) => le(idx(a), 2))),
    pending: "Staging liquidity",
    done: "Liquidity staged",
  };
};

export const poolPlan = async (): Promise<TxPlan | null> => {
  const c = await readCollection();
  const p = c && (await readPool(c));
  if (!c.fnd || !p) return null;
  const f = c.fnd;
  const [rf, rw] = await Promise.all([readAccount(f.fndReserve), readAccount(f.wthruReserve)]);
  if (!tokenAmount(rf?.data) || !tokenAmount(rw?.data)) return null;
  return {
    review: "Add staged liquidity to the pool",
    rw: [f.fndReserve, f.wthruReserve, f.lpReserve, p.address, p.vaultOne, p.vaultTwo, p.lpMint],
    ro: [c.address, AMM, TOKEN],
    data: (idx) => cat(le(10, 4), ...[c.address, f.fndReserve, f.wthruReserve, f.lpReserve, AMM, p.address, p.vaultOne, p.vaultTwo, p.lpMint, TOKEN].map((a) => le(idx(a), 2))),
    pending: "Adding to the pool",
    done: "Pool settled",
  };
};


export interface Market {
  supply: bigint; released: bigint; pending: bigint; minted: bigint; burned: bigint; perMint: bigint;
  stagedFnd: bigint; stagedWthru: bigint; lpHeld: bigint; lpSupply: bigint; liquidityPending: bigint;
  pool: Pool;
}

export async function readMarket(c: Collection): Promise<Market | null> {
  if (!c.fnd) return null;
  const f = c.fnd;
  const one = await readAccounts([f.pool, f.mint, f.fndReserve, f.wthruReserve, f.lpReserve]);
  const pd = one.get(f.pool)?.data;
  if (!pd || !pd.length) return null;
  const meta = amm.parseAmmPoolMetadata(pd);
  const two = await readAccounts([meta.vaultOne, meta.vaultTwo, meta.lpMint]);
  const fndOne = meta.mintOne === f.mint;
  const r1 = tokenAmount(two.get(meta.vaultOne)?.data), r2 = tokenAmount(two.get(meta.vaultTwo)?.data);
  const pool: Pool = { address: f.pool, vaultOne: meta.vaultOne, vaultTwo: meta.vaultTwo, fndVault: fndOne ? meta.vaultOne : meta.vaultTwo, thruVault: fndOne ? meta.vaultTwo : meta.vaultOne, lpMint: meta.lpMint, feeBps: meta.swapFeeBps, fnd: fndOne ? r1 : r2, wthru: fndOne ? r2 : r1 };
  const supplyOf = (d?: Uint8Array) => (d && d.length ? token.decodeTokenMintAccount(d)?.supply ?? 0n : 0n);
  const minted = supplyOf(one.get(f.mint)?.data);
  return {
    supply: f.supply, released: f.released, pending: f.pending, minted, burned: f.released > minted ? f.released - minted : 0n, perMint: c.fndPerMint,
    stagedFnd: tokenAmount(one.get(f.fndReserve)?.data), stagedWthru: tokenAmount(one.get(f.wthruReserve)?.data), lpHeld: tokenAmount(one.get(f.lpReserve)?.data), lpSupply: supplyOf(two.get(meta.lpMint)?.data), liquidityPending: c.liquidityPending, pool,
  };
}

export interface PoolTx { signature: string; slot: bigint; ok: boolean }

export async function recentPoolTxs(pool: string, n: number): Promise<PoolTx[]> {
  try {
    const r = await client.ctx.query.listTransactionsForAccount({ account: { value: bytesOf(pool) }, page: new PageRequest({ pageSize: n }).toProto() }, client.ctx.callOptions);
    type Row = { signature?: { value: Uint8Array }; slot?: bigint; executionResult?: { vmError: number; userErrorCode: bigint } };
    return (r.transactions as Row[]).filter((t) => t.signature).map((t) => ({
      signature: Signature.from(t.signature!.value).toThruFmt(),
      slot: t.slot ?? 0n,
      ok: !t.executionResult || (!t.executionResult.vmError && !t.executionResult.userErrorCode),
    }));
  } catch {
    return [];
  }
}
