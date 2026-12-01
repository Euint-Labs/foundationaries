import { createContext, useCallback, useContext, useEffect, useState } from "react";
import type { ReactNode } from "react";
import { BrowserSDK, ThruNetwork } from "@thru/wallet";
import { API_KEY, NETWORK, RPC, WALLET_URL, addressUrl } from "./config";

export const sdk = new BrowserSDK({ iframeUrl: WALLET_URL, rpcUrl: RPC, network: ThruNetwork.Betanet, apiKey: API_KEY, developerMode: import.meta.env.DEV });

type Status = "starting" | "ready" | "connecting" | "down";
interface WalletCtx { address: string; status: Status; error: string; connect: () => Promise<string>; openMenu: (el: HTMLElement, balances?: Record<string, string>) => Promise<void> }
const Ctx = createContext<WalletCtx | null>(null);

let started: Promise<void> | null = null;
const start = () => (started ??= sdk.initialize().catch((e) => { started = null; throw e; }));

export function walletText(e: unknown) {
  const code = String((e as { code?: string })?.code ?? "");
  const m = e instanceof Error ? e.message : String(e);
  if (code === "USER_REJECTED" || /reject|cancel|denied|closed/i.test(m)) return "You cancelled it in the wallet";
  if (code === "INSUFFICIENT_FUNDS") return "Not enough THRU in this wallet";
  if (code === "ACCOUNT_CHANGED") return "The wallet switched account. Nothing was sent. Start again.";
  if (code === "NETWORK_CHANGED") return "The wallet changed network. Nothing was sent.";
  if (/iframe ready timeout|iframe/i.test(m)) return "The wallet is not loading right now. Try again in a minute.";
  if (code === "TIMEOUT" || /timeout|timed out/i.test(m)) return "The wallet did not answer in time";
  if (code === "NETWORK_ERROR" || /failed to fetch|network/i.test(m)) return "The network did not answer. Nothing was sent. Try again in a moment.";
  return m;
}

export function WalletProvider({ children }: { children: ReactNode }) {
  const [address, setAddress] = useState("");
  const [status, setStatus] = useState<Status>("starting");
  const [error, setError] = useState("");

  useEffect(() => {
    const pick = () => setAddress(sdk.isConnected() ? sdk.getSelectedAccount()?.address ?? "" : "");
    sdk.setTheme("system");
    start().then(() => { setStatus("ready"); pick(); }, () => setStatus("down"));
    sdk.on("connect", pick);
    sdk.on("accountChanged", pick);
    sdk.on("disconnect", () => setAddress(""));
    return () => { sdk.off("connect", pick); sdk.off("accountChanged", pick); };
  }, []);

  const connect = useCallback(async () => {
    setError("");
    setStatus("connecting");
    try {
      await start();
      await sdk.connect({ metadata: { appId: location.origin, appName: "Foundationaries" } });
      const a = sdk.getSelectedAccount()?.address ?? "";
      setAddress(a);
      setStatus("ready");
      return a;
    } catch (e) {
      setError(walletText(e));
      setStatus(started ? "ready" : "down");
      return "";
    }
  }, []);

  const openMenu = useCallback(async (el: HTMLElement, balances?: Record<string, string>) => {
    const r = el.getBoundingClientRect();
    const res = await sdk.openAccountMenu({ anchor: { x: r.left, y: r.top, width: r.width, height: r.height }, align: "right", network: NETWORK, explorerUrl: address ? addressUrl(address) : undefined, balances });
    if (res.action === "signed-out") setAddress("");
    else if (res.selectedAccount !== undefined) setAddress(res.selectedAccount?.address ?? "");
  }, [address]);

  return <Ctx.Provider value={{ address, status, error, connect, openMenu }}>{children}</Ctx.Provider>;
}

export function useWallet() {
  const c = useContext(Ctx);
  if (!c) throw new Error("WalletProvider missing");
  return c;
}
