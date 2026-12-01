import sys

P = lambda t: {"primitive": t}
REF = lambda n: {"type-ref": {"name": n}}

def arr(elem, size):
    s = {"literal": {"u64": size}} if isinstance(size, int) else {"field-ref": {"path": [size]}}
    return {"array": {"size": s, "element-type": elem}}

def struct(name, fields):
    return {"name": name, "kind": {"struct": {"packed": True, "fields": [{"name": n, "field-type": t} for n, t in fields]}}}

def envelope(name, tag_name, tag_type, variants):
    return struct(name, [(tag_name, P(tag_type)), ("payload", {"enum": {"packed": True, "tag-ref": {"field-ref": {"path": [tag_name]}},
        "variants": [{"name": v, "tag-value": i, "variant-type": REF(t)} for i, v, t in variants]}})])

KEY = REF("Pubkey")
PARAMS = REF("Params")
types = [
    struct("Pubkey", [("bytes", arr(P("u8"), 32))]),
    struct("Hash", [("bytes", arr(P("u8"), 32))]),
    struct("Params", [("price", P("u64")), ("edition", P("u32")), ("max_floors", P("u16")), ("dev_bps", P("u16")), ("foundation_bps", P("u16")),
        ("liquidity_bps", P("u16")), ("demolish_bps", P("u16")), ("reserved", P("u16")), ("burn_base", P("u64")), ("burn_step", P("u64"))]),
    envelope("FndInstruction", "instruction_type", "u32", [
        (0, "init", "InitArgs"), (1, "mint", "MintArgs"), (2, "transfer", "TransferArgs"), (3, "sign", "SignArgs"),
        (4, "add_foundation", "FoundationArgs"), (5, "demolish", "DemolishArgs"), (6, "set_params", "SetParamsArgs"), (7, "set_paused", "SetPausedArgs"),
        (8, "set_fnd", "SetFndArgs"), (9, "stage_liquidity", "StageArgs"), (10, "add_liquidity", "PoolArgs"),
        (11, "set_growth", "SetGrowthArgs"), (12, "set_guests", "SetGuestsArgs")]),
    struct("InitArgs", [("collection_idx", P("u16")), ("reserved", P("u16")), ("params", PARAMS), ("dev", KEY), ("proof_size", P("u32")), ("proof", arr(P("u8"), "proof_size"))]),
    struct("MintArgs", [("collection_idx", P("u16")), ("piece_idx", P("u16")), ("payer_idx", P("u16")), ("dev_idx", P("u16")), ("proof_size", P("u32")), ("proof", arr(P("u8"), "proof_size"))]),
    struct("TransferArgs", [("collection_idx", P("u16")), ("piece_idx", P("u16")), ("new_owner", KEY)]),
    struct("SignArgs", [("collection_idx", P("u16")), ("piece_idx", P("u16")), ("signer_idx", P("u16")), ("signer_fnd_idx", P("u16"))]),
    struct("FoundationArgs", [("collection_idx", P("u16")), ("piece_idx", P("u16")), ("payer_idx", P("u16")), ("reserved", P("u16")), ("amount", P("u64"))]),
    struct("DemolishArgs", [("collection_idx", P("u16")), ("piece_idx", P("u16")), ("owner_idx", P("u16")), ("dev_idx", P("u16"))]),
    struct("SetParamsArgs", [("collection_idx", P("u16")), ("reserved", P("u16")), ("params", PARAMS)]),
    struct("SetPausedArgs", [("collection_idx", P("u16")), ("paused", P("u8"))]),
    struct("SetFndArgs", [("collection_idx", P("u16")), ("reserved", P("u16")), ("fnd_mint", KEY), ("fnd_reserve", KEY), ("wthru_reserve", KEY),
        ("lp_reserve", KEY), ("pool", KEY), ("fnd_per_mint", P("u64")), ("fnd_supply", P("u64"))]),
    struct("StageArgs", [(n, P("u16")) for n in ("collection_idx", "wthru_program_idx", "wthru_vault_idx", "wthru_mint_idx", "fnd_mint_idx",
        "fnd_reserve_idx", "wthru_reserve_idx", "token_program_idx", "pool_idx", "vault_one_idx", "vault_two_idx")]),
    struct("PoolArgs", [(n, P("u16")) for n in ("collection_idx", "fnd_reserve_idx", "wthru_reserve_idx", "lp_reserve_idx", "amm_program_idx",
        "pool_idx", "vault_one_idx", "vault_two_idx", "lp_mint_idx", "token_program_idx")]),
    struct("SetGrowthArgs", [("collection_idx", P("u16")), ("holder_mult", P("u16")), ("cooldown_ns", P("u64")), ("guest_fee", P("u64"))]),
    struct("SetGuestsArgs", [("collection_idx", P("u16")), ("piece_idx", P("u16")), ("closed", P("u8")), ("reserved", arr(P("u8"), 3))]),
    envelope("FndProgramAccount", "account_type", "u8", [(1, "collection", "Collection"), (2, "piece", "Piece")]),
    struct("Collection", [("paused", P("u8")), ("reserved", P("u16")), ("minted", P("u32")), ("liquidity_pending", P("u64")), ("params", PARAMS),
        ("authority", KEY), ("dev", KEY), ("fnd_mint", KEY), ("fnd_per_mint", P("u64")), ("fnd_supply", P("u64")), ("fnd_released", P("u64")),
        ("fnd_pending", P("u64")), ("fnd_reserve", KEY), ("wthru_reserve", KEY), ("lp_reserve", KEY), ("pool", KEY),
        ("cooldown_ns", P("u64")), ("guest_fee", P("u64")), ("holder_mult", P("u16")), ("growth_reserved", arr(P("u16"), 3))]),
    struct("Floor", [("signer", KEY), ("sig", arr(P("u8"), 64)), ("producer", KEY), ("hash", REF("Hash")), ("block_time", P("u64")),
        ("x", P("i8")), ("w", P("u8")), ("dx", P("i8")), ("reserved", arr(P("u8"), 5))]),
    struct("Piece", [("state", P("u8")), ("signable", P("u8")), ("floors", P("u8")), ("id", P("u32")), ("owner", KEY), ("minted_slot", P("u64")),
        ("floor", arr(REF("Floor"), "floors"))]),
    envelope("FndEvent", "event_type", "u64", [(1, "minted", "Event"), (2, "signed", "Event"), (3, "transferred", "Event"), (4, "foundation", "Event"), (5, "demolished", "Event"), (6, "staged", "Event"), (7, "pooled", "Event"), (8, "guests", "Event")]),
    struct("Event", [("id", P("u32")), ("floors", P("u8")), ("reserved", arr(P("u8"), 3)), ("who", KEY), ("amount", P("u64")), ("slot", P("u64"))]),
]

def dump(v, ind=0):
    pad = "  " * ind
    out = []
    if isinstance(v, dict):
        for k, x in v.items():
            if isinstance(x, (dict, list)) and x:
                out.append(f"{pad}{k}:")
                out.extend(dump(x, ind + 1))
            else:
                out.append(f"{pad}{k}: {scalar(x)}")
    elif isinstance(v, list):
        for x in v:
            if isinstance(x, (dict, list)):
                sub = dump(x, ind + 1)
                sub[0] = pad + "- " + sub[0].lstrip()
                out.extend(sub)
            else:
                out.append(f"{pad}- {scalar(x)}")
    return out

def scalar(x):
    if x is True: return "true"
    if x is None: return "null"
    if isinstance(x, list) and not x: return "[]"
    if isinstance(x, str): return '"' + x + '"'
    return str(x)

doc = {"abi": {"package": "euintlabs.program.foundationaries", "name": "Foundationaries", "abi-version": 1, "package-version": "0.3.0",
    "description": "Foundationaries: buildings raised by passkey signatures, settled on chain", "imports": [],
    "options": {"program-metadata": {"root-types": {"instruction-root": "FndInstruction", "account-root": "FndProgramAccount",
        "errors": None, "events": "FndEvent"}}}}, "types": types}
open(sys.argv[1], "w", encoding="utf-8", newline=chr(10)).write(chr(10).join(dump(doc)) + chr(10))
