import { spawnSync } from "node:child_process";
import { webcrypto, createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import {
  PASSKEY_MANAGER_PROGRAM_ADDRESS as PM,
  createAuthorityRecord,
  createValidateChallenge,
  deriveWalletAddress,
  encodeCreateInstruction,
  encodeValidateInstruction,
  normalizeLowS,
  parseWalletNonce,
} from "@thru/programs/passkey-manager";
import { Pubkey } from "@thru/sdk";

globalThis.crypto ??= webcrypto;
const subtle = webcrypto.subtle;
const FND = process.argv[2];
const DEV = process.env.FND_DEV;
const EOA = process.env.FND_EOA;
const KEYFILE = process.env.FND_KEYFILE;
const ERR = { 0x5005: "NOT_AUTHORITY", 0x5006: "NOT_OWNER", 0x5008: "SOLD_OUT", 0x500a: "NOT_PASSKEY", 0x500b: "NOT_SIGNABLE", 0x500c: "ALREADY_SIGNED", 0x500d: "MAX_FLOORS", 0x5010: "DEMOLISHED" };
const hex = (b) => Buffer.from(b).toString("hex");
const b64url = (b) => Buffer.from(b).toString("base64").replace(/\+/g, "-").replace(/\//g, "_").replace(/=+$/, "");
const results = [];

function cli(args) {
  const o = spawnSync("thru", ["--json", ...args], { encoding: "utf8" });
  try { return JSON.parse(o.stdout || o.stderr); } catch { return { raw: (o.stdout || o.stderr).slice(0, 400) }; }
}
const bytesOf = (a) => Pubkey.from(a).toBytes();
const pda = (program, seed) => Pubkey.from(createHash("sha256").update(Buffer.concat([Buffer.from(bytesOf(program)), Buffer.from([0]), seed])).digest()).toThruFmt();
const seed32 = (label, id) => { const b = Buffer.alloc(32); b.write(label); if (id !== undefined) b.writeUInt32LE(id, 8); return b; };
const proof = (a) => Buffer.from(cli(["txn", "make-state-proof", "creating", a]).makeStateProof.proof_data_hex, "hex");
const data = (a) => Buffer.from(cli(["getaccountinfo", a]).account_info?.data ?? "", "base64");
const balance = (a) => BigInt(cli(["getbalance", a]).balance?.balance ?? 0);
function sorted(keys) {
  if (keys.length < 2) return keys;
  const order = cli(["txn", "sort", ...keys]);
  return [...keys].sort((a, b) => order[a] - order[b]);
}
function exec(program, payload, rw, ro) {
  const args = ["txn", "execute", "--fee-payer", "default", "--compute-units", "400000000", "--memory-units", "256", "--state-units", "64"];
  for (const k of rw) args.push("--readwrite-accounts", k);
  for (const k of ro) args.push("--readonly-accounts", k);
  return cli([...args, program, hex(payload)]);
}
function outcome(label, r, expect) {
  const ok = r.transaction_execute?.status === "success";
  const code = r.error?.user_error_code_hex ? Number(BigInt(r.error.user_error_code_hex)) : undefined;
  const name = ok ? "ok" : ERR[code] ?? (r.error?.user_error_code_hex || JSON.stringify(r).slice(0, 160));
  const pass = expect ? !ok && name === expect : ok;
  results.push(pass);
  if (!pass && !ok) console.log(JSON.stringify(r.error ?? r).slice(0, 700));
  console.log(`${pass ? "PASS" : "FAIL"} ${label}${ok ? `  cu=${r.transaction_execute.compute_units_consumed}` : `  -> ${name}`}`);
  return ok;
}
function check(label, cond) { results.push(!!cond); console.log(`${cond ? "PASS" : "FAIL"} ${label}`); }

async function newWallet(kind) {
  const seed = webcrypto.getRandomValues(new Uint8Array(32));
  const wallet = Pubkey.from(await deriveWalletAddress(seed, PM)).toThruFmt();
  let key = null, authority;
  if (kind === "passkey") {
    key = await subtle.generateKey({ name: "ECDSA", namedCurve: "P-256" }, false, ["sign", "verify"]);
    const raw = new Uint8Array(await subtle.exportKey("raw", key.publicKey));
    authority = createAuthorityRecord({ tag: 1, pubkeyX: raw.slice(1, 33), pubkeyY: raw.slice(33, 65) });
  } else {
    const dev = JSON.parse(readFileSync(KEYFILE, "utf8"));
    authority = createAuthorityRecord({ tag: 2, pubkey: bytesOf(dev.public_key) }, BigInt(Math.floor(Date.now() / 1000) + 3600));
  }
  const r = exec(PM, encodeCreateInstruction({ walletAccountIdx: 2, authorityRecord: authority, seed, stateProof: proof(wallet) }), [wallet], []);
  if (r.transaction_execute?.status !== "success") throw new Error("wallet create failed " + JSON.stringify(r).slice(0, 300));
  return { wallet, key };
}

async function viaWallet(label, w, rw, ro, make, expect) {
  const rwAll = [...new Set([...rw, w.wallet])].filter((k) => k !== DEV), roAll = [...new Set([...ro, FND])].filter((k) => k !== DEV);
  const accounts = [DEV, PM, ...sorted(rwAll), ...sorted(roAll)];
  const idx = Object.fromEntries(accounts.map((a, i) => [a, i]));
  const target = { programIdx: idx[FND], instructionData: new Uint8Array(make(idx)) };
  const walletIdx = idx[w.wallet];
  let r = new Uint8Array(32), s = new Uint8Array(32), authenticatorData = new Uint8Array(0), clientDataJSON = new Uint8Array(0);
  if (w.key) {
    const challenge = await createValidateChallenge(parseWalletNonce(data(w.wallet)), accounts, walletIdx, 0, target);
    const rpIdHash = new Uint8Array(await subtle.digest("SHA-256", new TextEncoder().encode("localhost")));
    authenticatorData = new Uint8Array([...rpIdHash, 0x05, 0, 0, 0, 1]);
    clientDataJSON = new TextEncoder().encode(JSON.stringify({ type: "webauthn.get", challenge: b64url(challenge), origin: "http://localhost", crossOrigin: false }));
    const clientHash = new Uint8Array(await subtle.digest("SHA-256", clientDataJSON));
    const sig = new Uint8Array(await subtle.sign({ name: "ECDSA", hash: "SHA-256" }, w.key.privateKey, new Uint8Array([...authenticatorData, ...clientHash])));
    r = sig.slice(0, 32); s = normalizeLowS(sig.slice(32, 64));
  }
  const res = exec(PM, encodeValidateInstruction({ walletAccountIdx: walletIdx, authIdx: 0, targetInstruction: target, signatureR: r, signatureS: s, authenticatorData, clientDataJSON }), rwAll, roAll);
  if (res.error?.signature) console.log("SIG", res.error.signature);
  const okk = outcome(label, res, expect);
  if (process.env.STOP_ON_FAIL && !okk && !expect) process.exit(1);
  return { ok: okk, r, s };
}

const u16 = (v) => { const b = Buffer.alloc(2); b.writeUInt16LE(v); return b; };
const u32 = (v) => { const b = Buffer.alloc(4); b.writeUInt32LE(v); return b; };
const u64 = (v) => { const b = Buffer.alloc(8); b.writeBigUInt64LE(BigInt(v)); return b; };
const params = Buffer.concat([u64(2000), u32(40), u16(64), u16(5000), u16(3000), u16(2000), u16(500), u16(0), u64(10_000_000_000n), u64(10_000_000_000n)]);
const piece = (state) => ({ state: state[1], signable: state[2], floors: state[3], id: state.readUInt32LE(4), owner: Pubkey.from(state.subarray(8, 40)).toThruFmt(),
  floor: (i) => { const o = 48 + i * 176; return { signer: Pubkey.from(state.subarray(o, o + 32)).toThruFmt(), sig: state.subarray(o + 32, o + 96), x: state.readInt8(o + 168), w: state[o + 169], dx: state.readInt8(o + 170) }; } });

const COLL = pda(FND, seed32("foundationaries"));
console.log("collection", COLL);
if (!data(COLL).length) {
  const p = proof(COLL);
  const init = exec(FND, Buffer.concat([u32(0), u16(2), u16(0), params, Buffer.from(bytesOf(DEV)), u32(p.length), p]), [COLL], []);
  outcome("init collection (2000 raw, 40, 64 floors, 50/30/20, demolish 5%)", init);
}

const A = await newWallet("passkey"), B = await newWallet("passkey"), S = await newWallet("session");
for (const w of [A, B]) { const t = cli(["transfer", "default", w.wallet, "6000"]); if (!t.transfer) throw new Error("funding failed " + JSON.stringify(t).slice(0, 200)); }
console.log("A", A.wallet, "B", B.wallet, "session", S.wallet);

const minted = data(COLL).readUInt32LE(4);
const P1 = pda(FND, seed32("piece", minted + 1));
const devBefore = balance(DEV), collBefore = balance(COLL), aBefore = balance(A.wallet);
const pp = proof(P1);
globalThis.lastSig = null;
const m = await viaWallet("A mints piece " + (minted + 1) + " with a passkey", A, [COLL, P1, DEV], [], (i) => Buffer.concat([u32(1), u16(i[COLL]), u16(i[P1]), u16(i[A.wallet]), u16(i[DEV]), u32(pp.length), pp]));
const p1 = piece(data(P1));
check(`split: A -${aBefore - balance(A.wallet)}, piece ${balance(P1)}, collection +${balance(COLL) - collBefore}, dev +${balance(DEV) - devBefore}`,
  aBefore - balance(A.wallet) === 2000n && balance(P1) === 600n && balance(COLL) - collBefore === 400n);
check("founder floor stores A and A's exact signature", p1.floors === 1 && p1.owner === A.wallet && p1.floor(0).signer === A.wallet && hex(p1.floor(0).sig) === hex(m.r) + hex(m.s));

const sign = (who) => (i) => Buffer.concat([u32(3), u16(i[COLL]), u16(i[P1]), u16(i[who.wallet]), u16(0)]);
const transfer = (to) => (i) => Buffer.concat([u32(2), u16(i[COLL]), u16(i[P1]), Buffer.from(bytesOf(to))]);
await viaWallet("A signs its own unhanded piece", A, [P1], [COLL], sign(A), "NOT_SIGNABLE");
await viaWallet("A hands piece to B", A, [P1], [COLL], transfer(B.wallet));
const b = await viaWallet("B signs a floor with a passkey", B, [P1], [COLL], sign(B));
const p2 = piece(data(P1));
check(`floor 2 by B stored (floors ${p2.floors}, x ${p2.floor(1).x} w ${p2.floor(1).w} dx ${p2.floor(1).dx})`, p2.floors === 2 && p2.floor(1).signer === B.wallet && hex(p2.floor(1).sig) === hex(b.r) + hex(b.s) && p2.floor(1).w > 0);
await viaWallet("B signs twice in a row", B, [P1], [COLL], sign(B), "NOT_SIGNABLE");
await viaWallet("B hands piece back to A", B, [P1], [COLL], transfer(A.wallet));
await viaWallet("A signs again (already has a floor)", A, [P1], [COLL], sign(A), "ALREADY_SIGNED");

const P2 = pda(FND, seed32("piece", minted + 2)), pp2 = proof(P2);
await viaWallet("session-key wallet mints", S, [COLL, P2, DEV], [], (i) => Buffer.concat([u32(1), u16(i[COLL]), u16(i[P2]), u16(i[S.wallet]), u16(i[DEV]), u32(pp2.length), pp2]), "NOT_PASSKEY");

const f0 = balance(P1);
await viaWallet("B adds 1000 to piece foundation (passkey)", B, [P1], [COLL], (i) => Buffer.concat([u32(4), u16(i[COLL]), u16(i[P1]), u16(i[B.wallet]), u16(0), u64(1000)]));
const eoaList = [DEV, FND, ...sorted([P1]), ...sorted([COLL, EOA])];
const ei = Object.fromEntries(eoaList.map((a, k) => [a, k]));
outcome("dev key adds 500 to foundation (plain key, EOA path)", exec(FND, Buffer.concat([u32(4), u16(ei[COLL]), u16(ei[P1]), u16(0), u16(0), u64(500)]), [P1], [COLL, EOA]));
check(`foundation ${f0} -> ${balance(P1)} (+1500)`, balance(P1) - f0 === 1500n);

const held = balance(P1), aB = balance(A.wallet), dB = balance(DEV);
await viaWallet("A demolishes piece", A, [P1, DEV], [COLL], (i) => Buffer.concat([u32(5), u16(i[COLL]), u16(i[P1]), u16(i[A.wallet]), u16(i[DEV])]));
const fee = held * 500n / 10000n;
check(`demolish paid A ${balance(A.wallet) - aB} (95% of ${held}) and dev ${balance(DEV) - dB} (5%)`, balance(A.wallet) - aB === held - fee && piece(data(P1)).state === 2);
await viaWallet("sign a demolished piece", A, [P1], [COLL], sign(A), "DEMOLISHED");
console.log(`${results.length} checks, ${results.filter((x) => !x).length} failed`);
