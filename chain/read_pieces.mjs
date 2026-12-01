import { spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { writeFileSync } from "node:fs";
import { Pubkey } from "@thru/sdk";

const FND = process.argv[2];
const OUT = process.argv[3] ?? "pieces.json";
const raw = (args) => spawnSync("thru", ["--json", ...args], { encoding: "utf8" }).stdout;
const bytesOf = (a) => Pubkey.from(a).toBytes();
const addr = (b) => Pubkey.from(Uint8Array.from(b)).toThruFmt();
const pda = (seed) => addr(createHash("sha256").update(Buffer.concat([Buffer.from(bytesOf(FND)), Buffer.from([0]), seed])).digest());
const seed32 = (label, id) => { const b = Buffer.alloc(32); b.write(label); if (id !== undefined) b.writeUInt32LE(id, 8); return b; };
const data = (a) => { const m = /"data":\s*"([^"]*)"/.exec(raw(["getaccountinfo", a])); return Buffer.from(m ? m[1] : "", "base64"); };
const balance = (a) => { const m = /"balance":\s*(\d+)/.exec(raw(["getbalance", a])); return m ? m[1] : "0"; };
const hex = (b) => Buffer.from(b).toString("hex");

const COLL = pda(seed32("foundationaries"));
const c = data(COLL);
const collection = { address: COLL, minted: c.readUInt32LE(4), edition: c.readUInt32LE(24), price: c.readBigUInt64LE(16).toString(),
  fnd: c.length >= 312 ? { perMint: c.readBigUInt64LE(152).toString(), supply: c.readBigUInt64LE(160).toString(), released: c.readBigUInt64LE(168).toString(), pending: c.readBigUInt64LE(176).toString() } : null };
const pieces = [];
for (let id = 1; id <= collection.minted; id++) {
  const address = pda(seed32("piece", id)), d = data(address);
  if (d.length < 48) continue;
  const n = d[3], floors = [];
  for (let i = 0; i < n; i++) {
    const o = 48 + i * 176, bt = d.readBigUInt64LE(o + 160);
    floors.push({ signer: addr(d.subarray(o, o + 32)), sig: hex(d.subarray(o + 32, o + 96)), producer: hex(d.subarray(o + 96, o + 128)), hash: hex(d.subarray(o + 128, o + 160)),
      blockTime: bt.toString(), hour: Number((bt / 1_000_000_000n / 3600n) % 24n), x: d.readInt8(o + 168), w: d[o + 169], dx: d.readInt8(o + 170) });
  }
  pieces.push({ id: d.readUInt32LE(4), address, state: d[1] === 2 ? "demolished" : "live", signable: d[2] === 1, owner: addr(d.subarray(8, 40)), mintedSlot: d.readBigUInt64LE(40).toString(), foundation: balance(address), floors });
}
writeFileSync(OUT, JSON.stringify({ network: "betanet", program: FND, readAt: new Date().toISOString(), collection, pieces }, null, 1));
console.log(`${pieces.length} pieces, ${pieces.reduce((a, p) => a + p.floors.length, 0)} floors -> ${OUT}`);
