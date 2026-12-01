import { useRef } from "react";
import { Link, NavLink, Outlet } from "react-router-dom";
import { useWallet } from "./wallet";
import { useChain } from "./state";
import { short } from "./bytes";
import { thru } from "./format";
import { NETWORK } from "./config";

const NAV: Array<[string, string]> = [["/", "Town"], ["/plot", "Take a plot"], ["/yours", "Yours"], ["/fnd", "FND"], ["/rules", "Rules"]];

function WalletChip() {
  const { address, status, error, connect, openMenu } = useWallet();
  const { balance } = useChain();
  const el = useRef<HTMLButtonElement>(null);
  if (!address) {
    return (
      <div className="who">
        {error && <span className="who-err" role="alert">{error}</span>}
        <button type="button" className="who-btn connect" disabled={status === "connecting"} onClick={() => connect()}>{status === "connecting" ? "Connecting" : "Connect"}</button>
      </div>
    );
  }
  const bal = balance == null ? "" : `${thru(balance)} THRU`;
  return (
    <div className="who">
      <button ref={el} type="button" className="who-btn" title={address} onClick={() => el.current && openMenu(el.current, bal ? { [address]: bal } : undefined)}>
        <b>{short(address)}</b>{bal && <span>{bal}</span>}
      </button>
    </div>
  );
}

export function Shell() {
  return (
    <div className="app">
      <header className="bar">
        <Link to="/" className="mark"><b>Foundationaries</b><span>$FNDCITY · {NETWORK}</span></Link>
        <nav>{NAV.map(([to, label]) => <NavLink key={to} to={to} end={to === "/"}>{label}</NavLink>)}</nav>
        <WalletChip />
      </header>
      <Outlet />
    </div>
  );
}
