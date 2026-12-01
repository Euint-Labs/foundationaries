import { Link } from "react-router-dom";
import { useChain } from "./state";
import { amount, count, thru } from "./format";

export function Rules() {
  const { coll } = useChain();
  const price = coll ? `${thru(coll.price)} THRU` : "the mint price";
  const foundation = coll ? `${coll.foundationBps / 100}%` : "Part";
  const keep = coll ? `${(10000 - coll.demolishBps) / 100}%` : "most";
  const floors = coll ? count(coll.maxFloors) : "64";
  const first = coll ? amount(coll.burnBase + coll.burnStep) : "20";
  const step = coll ? amount(coll.burnStep) : "10";
  const edition = coll ? count(coll.edition) : "40";
  const g = coll?.growth;
  const hours = g ? Number(g.cooldownNs / 3_600_000_000_000n) : 24;
  const cooldown = g && g.cooldownNs < 3_600_000_000_000n ? `${Number(g.cooldownNs / 1_000_000_000n)} seconds` : `${hours} hours`;
  const mult = g ? g.holderMult : 2;
  const guestFee = g ? `${thru(g.guestFee)} THRU` : "a small THRU fee";

  return (
    <main className="page rules">
      <h1 className="page-title">Rules</h1>

      <section>
        <h2>A building is a record of who held it</h2>
        <p>Every Foundationaries piece is a building in $FNDCITY. It starts with one floor and grows one floor at a time, and every floor is laid with a real passkey signature, by its holder or by a guest. Nothing on a building is drawn by hand or picked at random by us. Its shape and colour come from the chain.</p>
      </section>

      <section>
        <h2>Taking a plot</h2>
        <p>There are {edition} plots on betanet. Taking one costs {price}, and your passkey lays the first floor in the same transaction. {foundation} of the price stays inside the building as its foundation, and part of it goes to the FND pool. Plots fill in order along the terraces, so the next plot is always the one marked on the town.</p>
      </section>

      <section>
        <h2>Floors</h2>
        <p>There are two ways a building grows, up to {floors} floors.</p>
        <p>The holder can build on it. Your first floor on a building costs the normal burn. After that you can keep building on it yourself, one floor at a time with {cooldown} between your floors, and each of those repeat floors burns {mult}× as much FND.</p>
        <p>Anyone else can lay a guest floor on it, once per wallet, unless the holder has closed it to guests. A guest floor burns the normal amount of FND and puts {guestFee} into the building's foundation, so a building that draws builders grows faster and gets more valuable for whoever holds it.</p>
        <p>Floor 2 burns {first} FND, and each floor after that burns {step} more than the one before. The FND comes out of the wallet laying the floor and is gone for good. Handing a building on still works, and the new holder starts fresh.</p>
        <p>When a floor is laid, the program works out its position, width and lean from your passkey signature and the block it lands in, and stores them on chain. The wall colours come from the validator that produced that block and from the block hash. The site only draws what the chain stored.</p>
      </section>

      <section>
        <h2>Light</h2>
        <p>Each building shows the time of day its last floor was laid, in UTC: dawn from 05:00 to 07:59, day from 08:00 to 16:59, dusk from 17:00 to 19:59, and night the rest of the time. The town as a whole takes its light from the last floor laid anywhere in it.</p>
      </section>

      <section>
        <h2>Foundation</h2>
        <p>The foundation is THRU held by the building itself. Anyone can add to any building's foundation, and it shows as stones under the building in the town.</p>
      </section>

      <section>
        <h2>Demolishing</h2>
        <p>The holder can demolish a building. You get {keep} of its foundation and the building is gone for good: it leaves the town and can't be rebuilt.</p>
      </section>

      <section>
        <h2>FND</h2>
        <p>FND is the town's token. Its supply is fixed. It is only released when a plot is taken, and only as much as matches the THRU that plot sends to the pool, so every FND that exists came in next to real liquidity. The pool's liquidity tokens are held by the program and never withdrawn.</p>
        <p>Anyone can get FND on the <Link to="/fnd">FND page</Link>. Your passkey wraps THRU into wTHRU, then swaps it in the pool. If mints have left THRU waiting, anyone can settle it into the pool first. The site does that for you when you get FND.</p>
      </section>

      <section>
        <h2>Betanet</h2>
        <p>This is Thru's test network. THRU and FND here have no real value.</p>
      </section>
    </main>
  );
}
