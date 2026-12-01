import { AccountView, Pubkey, createThruClient } from "@thru/sdk";
import { API_KEY, PROGRAM, RPC } from "./config";
import { addrOf, pda, seed32 } from "./bytes";

export const client = createThruClient({ baseUrl: RPC, apiKey: API_KEY });

export interface Floor { signer: string; sig: Uint8Array; producer: Uint8Array; hash: Uint8Array; blockTime: bigint; hour: number; x: number; w: number; dx: number }
export interface Piece { id: number; address: string; live: boolean; signable: boolean; guestsClosed: boolean; owner: string; mintedSlot: bigint; foundation: bigint; floors: Floor[] }
export interface Collection {
  address: string; paused: boolean; minted: number; price: bigint; edition: number; maxFloors: number;
  foundationBps: number; demolishBps: number; burnBase: bigint; burnStep: bigint; dev: string;
  fnd: { mint: string; supply: bigint; released: bigint; pending: bigint; pool: string; fndReserve: string; wthruReserve: string; lpReserve: string } | null;
  liquidityPending: bigint;
  fndPerMint: bigint;
  growth: { cooldownNs: bigint; guestFee: bigint; holderMult: number } | null;
}

const ZERO = new Uint8Array(32);
const isZero = (b: Uint8Array) => b.every((x, i) => x === ZERO[i]);

const BUSY = /resource_exhausted|rate limit|429/i;
const wait = (ms: number) => new Promise((r) => setTimeout(r, ms));

export async function readAccount(address: string): Promise<{ data: Uint8Array; balance: bigint; owner: string } | null> {
  for (let attempt = 0; ; attempt++) {
    try {
      const a = await client.accounts.get(address, { view: AccountView.FULL });
      return { data: a.data?.data ?? new Uint8Array(), balance: a.meta?.balance ?? 0n, owner: a.meta?.owner?.toThruFmt() ?? "" };
    } catch (e) {
      const m = String(e);
      if (/not.?found/i.test(m)) return null;
      if (!BUSY.test(m) || attempt >= 5) throw new Error(BUSY.test(m) ? "The network is busy right now. Try again in a moment." : m);
      await wait(600 * 2 ** attempt);
    }
  }
}

type Raw = { data: Uint8Array; balance: bigint; owner: string };

export async function readAccounts(addresses: string[]): Promise<Map<string, Raw>> {
  const out = new Map<string, Raw>();
  const uniq = [...new Set(addresses)];
  for (let k = 0; k < uniq.length; k += 1000) {
    const items = uniq.slice(k, k + 1000);
    for (let attempt = 0; ; attempt++) {
      try {
        const r = await client.ctx.query.batchGetRawAccounts({ items: items.map((a) => ({ address: { value: Pubkey.from(a).toBytes() } })) }, client.ctx.callOptions);
        for (const a of items) {
          const v = r.accounts[a];
          if (!v || v.rawMeta.length < 56) continue;
          const m = new DataView(v.rawMeta.buffer, v.rawMeta.byteOffset, v.rawMeta.byteLength);
          out.set(a, { data: v.rawData ?? new Uint8Array(), balance: m.getBigUint64(48, true), owner: addrOf(v.rawMeta.slice(16, 48)) });
        }
        break;
      } catch (e) {
        const m = String(e);
        if (!BUSY.test(m) || attempt >= 5) throw new Error(BUSY.test(m) ? "The network is busy right now. Try again in a moment." : m);
        await wait(600 * 2 ** attempt);
      }
    }
  }
  return out;
}

export const collectionAddress = () => pda(PROGRAM, seed32("foundationaries"));
export const pieceAddress = (id: number) => pda(PROGRAM, seed32("piece", id));

export async function readCollection(): Promise<Collection> {
  const address = await collectionAddress();
  const a = await readAccount(address);
  if (!a || a.data.length < 152) throw new Error("collection not readable");
  const d = a.data, v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  const key = (o: number) => d.subarray(o, o + 32);
  const fndMint = d.length >= 312 ? key(120) : ZERO;
  return {
    growth: d.length >= 336 && v.getUint16(328, true) ? { cooldownNs: v.getBigUint64(312, true), guestFee: v.getBigUint64(320, true), holderMult: v.getUint16(328, true) } : null,
    address, paused: d[1] !== 0, fndPerMint: d.length >= 160 ? v.getBigUint64(152, true) : 0n, minted: v.getUint32(4, true), liquidityPending: v.getBigUint64(8, true),
    price: v.getBigUint64(16, true), edition: v.getUint32(24, true), maxFloors: v.getUint16(28, true),
    foundationBps: v.getUint16(32, true), demolishBps: v.getUint16(36, true),
    burnBase: v.getBigUint64(40, true), burnStep: v.getBigUint64(48, true), dev: addrOf(key(88)),
    fnd: isZero(fndMint) ? null : {
      mint: addrOf(fndMint), supply: v.getBigUint64(160, true), released: v.getBigUint64(168, true), pending: v.getBigUint64(176, true),
      fndReserve: addrOf(key(184)), wthruReserve: addrOf(key(216)), lpReserve: addrOf(key(248)), pool: addrOf(key(280)),
    },
  };
}

export function parsePiece(address: string, a: Raw | null | undefined): Piece | null {
  if (!a || a.data.length < 48) return null;
  const d = a.data, v = new DataView(d.buffer, d.byteOffset, d.byteLength);
  const floors: Floor[] = [];
  for (let i = 0; i < d[3]; i++) {
    const o = 48 + i * 176, bt = v.getBigUint64(o + 160, true);
    floors.push({
      signer: addrOf(d.slice(o, o + 32)), sig: d.slice(o + 32, o + 96), producer: d.slice(o + 96, o + 128), hash: d.slice(o + 128, o + 160),
      blockTime: bt, hour: Number((bt / 1_000_000_000n / 3600n) % 24n), x: v.getInt8(o + 168), w: d[o + 169], dx: v.getInt8(o + 170),
    });
  }
  return { id: v.getUint32(4, true), address, live: d[1] !== 2, signable: (d[2] & 1) === 1, guestsClosed: (d[2] & 2) === 2, owner: addrOf(d.slice(8, 40)), mintedSlot: v.getBigUint64(40, true), foundation: a.balance, floors };
}

export async function readPiece(id: number): Promise<Piece | null> {
  const address = await pieceAddress(id);
  return parsePiece(address, await readAccount(address));
}

export async function readPieces(minted: number): Promise<Piece[]> {
  const addrs = await Promise.all(Array.from({ length: minted }, (_, i) => pieceAddress(i + 1)));
  const got = await readAccounts(addrs);
  return addrs.map((a) => parsePiece(a, got.get(a))).filter((p): p is Piece => !!p);
}

export async function balanceOf(address: string): Promise<bigint> {
  const a = await readAccount(address);
  return a?.balance ?? 0n;
}
