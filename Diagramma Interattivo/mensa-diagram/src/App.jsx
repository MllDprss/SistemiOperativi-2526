import { useState } from "react";
import DiagrammaIpcs from "./diagramma_ipcs";
import UtenteLifecycle from "./utente_lifecycle";
import IPCTeoria from "./IPCTeoria";
import SpiegazioneCodice from "./spiegazione_codice";

export default function App() {
  const [tabAttivo, setTabAttivo] = useState("ipc");

  return (
    <div style={{
      position: 'fixed', top: 0, left: 0, right: 0, bottom: 0,
      background: '#020817', 
      display: 'flex', flexDirection: 'column', overflow: 'hidden'
    }}>
      
      {/* HEADER: BARRA DELLE SCHEDE */}
      <div style={{
        display: 'flex', justifyContent: 'center', gap: '20px', 
        padding: '16px', background: '#08101f', 
        borderBottom: '1px solid #1e293b', flexShrink: 0, flexWrap: 'wrap'
      }}>
        <button onClick={() => setTabAttivo("ipc")}
          style={{
            background: tabAttivo === "ipc" ? '#4ade8022' : 'transparent',
            color: tabAttivo === "ipc" ? '#4ade80' : '#94a3b8',
            border: `1px solid ${tabAttivo === "ipc" ? '#4ade80' : '#334155'}`,
            padding: '10px 28px', borderRadius: '6px', cursor: 'pointer', 
            fontFamily: "'Courier New', monospace", fontSize: '14px', fontWeight: 'bold',
            transition: 'all 0.2s'
          }}>Diagramma IPC</button>
        
        <button onClick={() => setTabAttivo("lifecycle")}
          style={{
            background: tabAttivo === "lifecycle" ? '#22d3ee22' : 'transparent',
            color: tabAttivo === "lifecycle" ? '#22d3ee' : '#94a3b8',
            border: `1px solid ${tabAttivo === "lifecycle" ? '#22d3ee' : '#334155'}`,
            padding: '10px 28px', borderRadius: '6px', cursor: 'pointer', 
            fontFamily: "'Courier New', monospace", fontSize: '14px', fontWeight: 'bold',
            transition: 'all 0.2s'
          }}>Lifecycle Utente</button>

        <button onClick={() => setTabAttivo("spiegazioni")}
          style={{
            background: tabAttivo === "spiegazioni" ? '#facc1522' : 'transparent',
            color: tabAttivo === "spiegazioni" ? '#facc15' : '#94a3b8',
            border: `1px solid ${tabAttivo === "spiegazioni" ? '#facc15' : '#334155'}`,
            padding: '10px 28px', borderRadius: '6px', cursor: 'pointer', 
            fontFamily: "'Courier New', monospace", fontSize: '14px', fontWeight: 'bold',
            transition: 'all 0.2s'
          }}>Spiegazioni Codice</button>

        <button onClick={() => setTabAttivo("teoria")}
          style={{
            background: tabAttivo === "teoria" ? '#a78bfa22' : 'transparent',
            color: tabAttivo === "teoria" ? '#a78bfa' : '#94a3b8',
            border: `1px solid ${tabAttivo === "teoria" ? '#a78bfa' : '#334155'}`,
            padding: '10px 28px', borderRadius: '6px', cursor: 'pointer', 
            fontFamily: "'Courier New', monospace", fontSize: '14px', fontWeight: 'bold',
            transition: 'all 0.2s'
          }}>Teoria IPC</button>

      </div>

      {/* CONTENUTO */}
      <div style={{ flex: 1, position: 'relative', overflow: 'hidden' }}>
        {tabAttivo === "ipc" && <DiagrammaIpcs />}
        {tabAttivo === "lifecycle" && <UtenteLifecycle />}
        {tabAttivo === "spiegazioni" && <SpiegazioneCodice />}
        {tabAttivo === "teoria" && <IPCTeoria />}
      </div>
      
    </div>
  );
}