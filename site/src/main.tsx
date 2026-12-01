import { StrictMode } from "react";
import { createRoot } from "react-dom/client";
import { BrowserRouter, Route, Routes } from "react-router-dom";
import "@fontsource-variable/archivo/wdth.css";
import "@fontsource/ibm-plex-mono/400.css";
import "@fontsource/ibm-plex-mono/500.css";
import "./styles.css";
import { WalletProvider } from "./wallet";
import { ChainProvider } from "./state";
import { TxProvider } from "./tx";
import { Shell } from "./Shell";
import { City } from "./city/City";
import { Plot } from "./Plot";
import { Yours } from "./Yours";
import { Market } from "./Market";
import { Rules } from "./Rules";

createRoot(document.getElementById("root") as HTMLElement).render(
  <StrictMode>
    <WalletProvider>
      <ChainProvider>
        <TxProvider>
          <BrowserRouter>
            <Routes>
              <Route element={<Shell />}>
                <Route index element={<City />} />
                <Route path="piece/:id" element={<City />} />
                <Route path="plot" element={<Plot />} />
                <Route path="yours" element={<Yours />} />
                <Route path="fnd" element={<Market />} />
                <Route path="rules" element={<Rules />} />
                <Route path="*" element={null} />
              </Route>
            </Routes>
          </BrowserRouter>
        </TxProvider>
      </ChainProvider>
    </WalletProvider>
  </StrictMode>,
);
