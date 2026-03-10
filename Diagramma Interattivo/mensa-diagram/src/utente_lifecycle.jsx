import { useState, useEffect, useRef, useCallback } from "react";

// ─── palette ───────────────────────────────────────────────────────────────
const C = {
  bg:    "#050b14",
  panel: "#080f1c",
  card:  "#0c1828",
  line:  "#1e293b",   // Linee rese un po' più visibili
  mq:    "#f97316",   
  sem:   "#a78bfa",   
  shm:   "#22d3ee",   
  ok:    "#4ade80",   
  warn:  "#facc15",   
  err:   "#f87171",   
  txt:   "#cbd5e1",   // Testo principale molto più chiaro (prima era grigio scuro)
  hi:    "#f8fafc",   
  dim:   "#64748b",   // Sostituito il blu scuro illeggibile con un grigio medio
  mut:   "#94a3b8",   // Colore per testi secondari ma leggibili
};

const STEPS = [
  {
    id: "born", label: "NASCITA", sub: "fork() + execve()", color: C.ok, icon: "⬡",
    desc: "Il responsabile chiama fork()+execve() passando argv: ftok_path, flag_ticket (0/1), id_gruppo (<0 leader, >0 membro, 0 singolo). Il processo carica le risorse IPC con _get (non _create) e inizializza i propri ArrayList.",
    ipc: [
      { kind: "shm", label: "shmem_get(stazioni) → sola lettura", color: C.shm },
      { kind: "shm", label: "shmem_get(par_aux, sim_status) → RO", color: C.shm },
      { kind: "sem", label: "sem_lock(ctrl_utenti, 0) → segnala init", color: C.sem },
    ], branch: null,
  },
  {
    id: "wait_open", label: "ATTESA OPEN", sub: "macchina a stati", color: C.shm, icon: "◈",
    desc: "Loop do-while sul semaforo sim_status[IDX_UTENTI]. Il responsabile fa sem_set_value(NOF_USERS×2) per ogni cambio di stato → ogni utente consuma un token. Il doppio (×2) copre OPEN e END_DAY. Il check stato_precedente evita i falsi risvegli.",
    ipc: [
      { kind: "sem", label: "sem_lock(sim_status, IDX_SEGNALA_UTENTI) — bloccante", color: C.sem },
      { kind: "shm", label: "shmem_read(&stato, &shmem_sim_status)", color: C.shm },
    ], branch: null,
  },
  {
    id: "ticket", label: "TIMBRATRICE", sub: "solo se flag_ticket = 1", color: C.warn, icon: "◉",
    desc: "L'utente invia SIPRequest{PROC_WAIT, PID, time_enqueue, 0} → controlla stato (finestra sicurezza) → attende risposta bloccante. Se riceve STOP_WAIT: mensa chiusa, esce. Se AVAILABLE: si blocca su sem_ticket_utenti aspettando che il terminale finisca di timbrare.",
    ipc: [
      { kind: "mq",  label: "mqueue_send(mq_ticket, PROC_WAIT, request)", color: C.mq },
      { kind: "shm", label: "controlla_stato_simulazione() — check pre-blocco", color: C.shm },
      { kind: "mq",  label: "mqueue_receive(mq_ticket, getpid(), response)", color: C.mq },
      { kind: "sem", label: "sem_lock(sem_ticket_utenti, 0) — attende timbratura", color: C.sem },
    ], branch: { cond: "flag_ticket == 0", skip: true, label: "salta" },
  },
  {
    id: "menu", label: "SCELTA MENU", sub: "ArrayList + random", color: C.shm, icon: "◧",
    desc: "Legge stazioni[] dalla shared memory (già caricata in RO). Costruisce available_dishes[s] con tutti gli indici dei piatti. Con GENERA_PROBABILITA(70%) decide se prendere caffè/dolce. Il campo menu_scelto[] parte tutto a CODICE_PIATTO_SCELTO(0).",
    ipc: [
      { kind: "shm", label: "array locale stazioni[] — già in memoria dal boot", color: C.shm },
    ], branch: null,
  },
  {
    id: "choose_station", label: "SCEGLIE STAZIONE", sub: "coda più corta", color: C.mq, icon: "⬡",
    desc: "Per ogni stazione ancora da visitare in staz_rimaste (ArrayList), chiama mqueue_msg_count → IPC_STAT su msgid. Sceglie quella con msg_qnum minore. La rimuove da staz_rimaste. La cassa è sempre visitata per ultima, fuori da questo meccanismo.",
    ipc: [
      { kind: "mq", label: "mqueue_msg_count(mq_srvc[s]) × staz_rimaste.length", color: C.mq },
    ], branch: null,
  },
  {
    id: "queue_station", label: "IN CODA STAZIONE", sub: "SIP PROC_WAIT / PROC_RETR", color: C.mq, icon: "◈",
    desc: "Prima richiesta → tipo PROC_WAIT. Retry (piatto esaurito) → tipo PROC_RETR (priorità più alta) + sem_release(sem_srvc, retry_sem_idx) per sbloccare l'operatore bloccato. Il payload è l'indice del piatto scelto. Poi check stato e attesa risposta bloccante.",
    ipc: [
      { kind: "mq",  label: "mqueue_send(mq_srvc[s], PROC_WAIT|PROC_RETR, request)", color: C.mq },
      { kind: "sem", label: "sem_release(sem_srvc[s], retry_idx) — solo su retry", color: C.sem },
      { kind: "shm", label: "controlla_stato_simulazione() — check pre-blocco", color: C.shm },
      { kind: "mq",  label: "mqueue_receive(mq_srvc[s], getpid(), response)", color: C.mq },
    ], branch: null,
  },
  {
    id: "station_outcome", label: "ESITO STAZIONE", sub: "AVAILABLE / FINISHED / STOP_WAIT", color: C.warn, icon: "⬡",
    desc: "AVAILABLE → sem_lock(sem_srvc[s], i_sem) — attende che l'operatore finisca il servizio. FINISHED → l'operatore è bloccato, scegli altro piatto da available_dishes[s] e torna in coda con PROC_RETR. CATEGORIA_FINITA → salta stazione. Se sia primi che secondi finiti → GIVE_UP.",
    ipc: [
      { kind: "sem", label: "sem_lock(sem_srvc_utenti[s], response.i_sem) — se AVAILABLE", color: C.sem },
    ], branch: { cond: "CATEGORIA_FINITA e (TS_PRIMI e TS_SECONDI entrambi esauriti)", skip: false, label: "GIVE_UP → non servito" },
  },
  {
    id: "cassa", label: "CASSA", sub: "bitmask octal payload", color: C.mq, icon: "◉",
    desc: "Payload costruito come bitmask: FIRST_CAT(01) | SECOND_CAT(02) | COFFEE_CAT(04) | DISCOUNT(010 se flag_ticket). L'operatore alla cassa legge i bit, somma i prezzi delle categorie presenti e applica lo sconto se il bit 3 è settato.",
    ipc: [
      { kind: "mq",  label: "mqueue_send(mq_srvc[CASSA], PROC_WAIT, bitmask_payload)", color: C.mq },
      { kind: "sem", label: "sem_lock(sem_srvc_utenti[CASSA], i_sem) — attende pagamento", color: C.sem },
    ], branch: null,
  },
  {
    id: "group_barrier", label: "BARRIERA GRUPPO", sub: "GRP_PRENOTA / singolo", color: C.sem, icon: "◧",
    desc: "Singolo → SIPRequest{payload=1} diretta ai tavoli. Gruppo → gestione_membri_gruppo(GRP_PRENOTA): il primo che arriva trova wait_groups=0, legge count_groups (membri ancora attivi), inizializza la barriera e prenota il tavolo per N persone. Tutti decrement wait_groups, poi sem_wait_zero aspetta che arrivi a 0.",
    ipc: [
      { kind: "sem", label: "sem_lock(mutex_groups, idx) — sezione critica", color: C.sem },
      { kind: "sem", label: "sem_lock(wait_groups, idx) — decrementa barriera", color: C.sem },
      { kind: "sem", label: "sem_wait_zero(wait_groups, idx, -1) — aspetta tutti", color: C.sem },
      { kind: "mq",  label: "mqueue_send(mq_tavoli, PROC_WAIT, N_posti) — solo primo", color: C.mq },
      { kind: "mq",  label: "mqueue_receive(mq_tavoli, getpid(), response) — solo primo", color: C.mq },
    ], branch: { cond: "STOP_WAIT dalla risposta tavoli", skip: false, label: "RINUNCIA → stat_rinuncia" },
  },
  {
    id: "eat", label: "CONSUMA PASTO", sub: "sleep proporzionale ai piatti", color: C.ok, icon: "◈",
    desc: "Tempo di consumazione calcolato per accumulo: primo(~10min ±30%) + secondo(~15min ±30%) + caffè(~5min ±30%). Ogni componente usa genera_valore_intervallo_percent(). Poi sleep_ns(min_consumazione * n_nano_secs) — notare: minuti non divisi per 60 qui.",
    ipc: [], branch: null,
  },
  {
    id: "leave_table", label: "LASCIA TAVOLO", sub: "sem_release tavoli", color: C.ok, icon: "⬡",
    desc: "Incrementa sem_tavoli di 1 — libera un posto. Il terminale tavoli è bloccato su sem_lock(sem_tavoli, 0) per il prossimo utente in attesa. Aggiorna le statistiche: STAT_UTENTI_SERVITI.",
    ipc: [
      { kind: "sem", label: "sem_release(sem_tavoli, 0) — libera il posto", color: C.sem },
      { kind: "shm", label: "shmem_read_lock + write_release → stat_utenti_serviti++", color: C.shm },
    ], branch: null,
  },
  {
    id: "end_day", label: "FINE GIORNATA", sub: "END_DAY / reset gruppo", color: C.shm, icon: "◧",
    desc: "Il processo attende END_DAY sullo stesso meccanismo sem_status (consuma il secondo token NOF_USERS×2). Solo i leader del gruppo ripristinano i semafori: sem_set_value(count_groups, idx, N_originale) e sem_set_value(wait_groups, idx, 0). Poi torna ad aspettare OPEN.",
    ipc: [
      { kind: "sem", label: "sem_lock(sim_status, IDX_UTENTI) — aspetta END_DAY", color: C.sem },
      { kind: "sem", label: "sem_set_value(count_groups, idx, N) — solo leader", color: C.sem },
      { kind: "sem", label: "sem_set_value(wait_groups, idx, 0) — solo leader", color: C.sem },
    ], branch: null,
  },
  {
    id: "death", label: "MORTE", sub: "END_SIM → exit()", color: C.err, icon: "⬡",
    desc: "Quando riceve END_SIM (clock.day > SIM_DURATION), il processo utente esegue sem_lock(ctrl_utenti, 0) per notificare la terminazione corretta al responsabile, stampa il log finale e chiama exit(EXIT_SUCCESS). atexit() libera gli ArrayList.",
    ipc: [
      { kind: "sem", label: "sem_lock(ctrl_utenti, 0) — notifica terminazione", color: C.sem },
    ], branch: null,
  },
];

const OUTCOMES = [
  { id: "servito",     color: C.ok,   label: "SERVITO",     desc: "Ha preso almeno 1 piatto e pagato alla cassa. Conta in num_utenti_serviti." },
  { id: "non_servito", color: C.warn, label: "NON SERVITO", desc: "Tutti i piatti di PRIMI e SECONDI erano esauriti. Esce senza mangiare. Conta in num_utenti_non_serviti." },
  { id: "rinuncia",    color: C.err,  label: "RINUNCIA",    desc: "Ha pagato ma non ha trovato posto a tavola prima della chiusura. Conta in num_utenti_rinuncia." },
];

const IPC_TAG = ({ kind, label, color }) => (
  <div style={{ display: "flex", alignItems: "flex-start", gap: 8, marginBottom: 8 }}>
    <span style={{
      fontSize: 10, padding: "3px 8px", borderRadius: 4,
      background: color + "22", color: color,
      border: `1px solid ${color}66`, fontWeight: "bold",
      fontFamily: "monospace", letterSpacing: 1,
      whiteSpace: "nowrap", marginTop: 1, flexShrink: 0,
    }}>
      {kind === "mq" ? "MQ" : kind === "sem" ? "SEM" : "SHM"}
    </span>
    <span style={{ fontSize: 13, color: C.txt, lineHeight: 1.5, fontFamily: "monospace" }}>
      {label}
    </span>
  </div>
);

export default function UtenteLifecycle() {
  const [activeStep, setActiveStep] = useState(0);
  const [playing, setPlaying] = useState(false);
  const [speed, setSpeed] = useState(2200);
  const intervalRef = useRef(null);

  const advance = useCallback(() => {
    setActiveStep(s => (s + 1) % STEPS.length);
  }, []);

  useEffect(() => {
    if (playing) {
      intervalRef.current = setInterval(advance, speed);
    } else {
      clearInterval(intervalRef.current);
    }
    return () => clearInterval(intervalRef.current);
  }, [playing, speed, advance]);

  const step = STEPS[activeStep];
  const progress = (activeStep / (STEPS.length - 1)) * 100;

  return (
    <div style={{
      width: '100%', height: '100%',
      background: C.bg, padding: "20px",
      fontFamily: "'Courier New', Courier, monospace",
      boxSizing: "border-box", overflowY: "auto", 
      display: "flex", flexDirection: "column"
    }}>
      {/* Header */}
      <div style={{ textAlign: "center", marginBottom: 24, flexShrink: 0 }}>
        <div style={{ fontSize: 13, letterSpacing: 4, color: C.mut, marginBottom: 6 }}>
          SIMULAZIONE MENSA — IPC SYSTEM V
        </div>
        <div style={{ fontSize: 18, letterSpacing: 2, color: C.hi, fontWeight: "bold" }}>
          CICLO DI VITA UTENTE
        </div>
      </div>

      <div style={{ flex: 1 }}>
        {/* Progress track */}
        <div style={{ maxWidth: 940, margin: "0 auto 24px", position: "relative" }}>
          <div style={{ display: "flex", justifyContent: "space-between", alignItems: "flex-start", position: "relative" }}>
            {/* Linea sfondo */}
            <div style={{ position: "absolute", top: 13, left: 14, right: 14, height: 3, background: C.line, zIndex: 0 }} />
            {/* Linea attiva */}
            <div style={{
              position: "absolute", top: 13, left: 14, height: 3,
              width: `calc(${progress}% - 28px * ${progress / 100})`,
              background: step.color, zIndex: 1, transition: "width 0.4s ease",
            }} />
            
            {STEPS.map((s, i) => {
              const done = i < activeStep;
              const active = i === activeStep;
              return (
                <button key={s.id} onClick={() => { setPlaying(false); setActiveStep(i); }} title={s.label}
                  style={{
                    position: "relative", width: 28, height: 28, borderRadius: "50%",
                    background: active ? s.color : done ? s.color + "55" : C.card,
                    border: `2px solid ${active ? s.color : done ? s.color + "88" : C.line}`,
                    cursor: "pointer", zIndex: 2, flexShrink: 0, transition: "all 0.25s",
                    boxShadow: active ? `0 0 12px ${s.color}99` : "none",
                    display: "flex", alignItems: "center", justifyContent: "center",
                    fontSize: 11, color: active ? C.bg : done ? s.color : C.mut, fontWeight: "bold", padding: 0
                  }}
                >{i + 1}</button>
              );
            })}
          </div>
          <div style={{ display: "flex", justifyContent: "space-between", marginTop: 8 }}>
            {STEPS.map((s, i) => (
              <div key={s.id} style={{
                fontSize: 10, letterSpacing: 0.5, textAlign: "center", fontWeight: i === activeStep ? "bold" : "normal",
                color: i === activeStep ? s.color : C.dim, width: 28, overflow: "visible", whiteSpace: "nowrap",
                transform: "translateX(-50%) translateX(14px)", transition: "color 0.25s",
              }}>
                {i === activeStep ? s.label.split(" ")[0] : ""}
              </div>
            ))}
          </div>
        </div>

        {/* Main card */}
        <div style={{ maxWidth: 940, margin: "0 auto", display: "grid", gridTemplateColumns: "1fr 1fr", gap: 16, minHeight: "260px" }}>
          {/* Info sx */}
          <div style={{
            background: C.card, border: `1px solid ${step.color}44`, borderRadius: 10, padding: "20px 24px",
            boxShadow: `0 0 20px ${step.color}15`, display: "flex", flexDirection: "column"
          }}>
            <div style={{ display: "flex", alignItems: "center", gap: 14, marginBottom: 16 }}>
              <div style={{
                width: 50, height: 50, borderRadius: 10, background: step.color + "18", border: `2px solid ${step.color}66`,
                display: "flex", alignItems: "center", justifyContent: "center", fontSize: 24, color: step.color, flexShrink: 0
              }}>{step.icon}</div>
              <div>
                <div style={{ fontSize: 18, color: step.color, letterSpacing: 2, fontWeight: "bold" }}>
                  {String(activeStep + 1).padStart(2, "0")}. {step.label}
                </div>
                <div style={{ fontSize: 13, color: C.mut, marginTop: 4 }}>
                  {step.sub}
                </div>
              </div>
            </div>
            <div style={{ fontSize: 14, color: C.txt, lineHeight: 1.6, borderTop: `1px solid ${C.line}`, paddingTop: 16, flex: 1 }}>
              {step.desc}
            </div>
            {step.branch && (
              <div style={{
                marginTop: 16, padding: "10px 14px", background: "#1c0a00", border: `1px solid ${C.warn}55`,
                borderRadius: 8, fontSize: 13, color: C.warn,
              }}>
                <span style={{ color: C.mut }}>⚠ BRANCH: </span>{step.branch.cond}{" → "}
                <span style={{ color: step.branch.label.includes("salta") ? C.shm : C.err, fontWeight: "bold" }}>
                  {step.branch.label}
                </span>
              </div>
            )}
          </div>

          {/* IPC dx */}
          <div style={{ background: C.card, border: `1px solid ${C.line}`, borderRadius: 10, padding: "20px 24px", display: "flex", flexDirection: "column" }}>
            <div style={{ fontSize: 12, letterSpacing: 2, color: C.mut, marginBottom: 16, textTransform: "uppercase" }}>
              Chiamate IPC — step {activeStep + 1}
            </div>
            <div style={{ flex: 1 }}>
              {step.ipc.length === 0 ? (
                <div style={{ fontSize: 13, color: C.dim, fontStyle: "italic" }}>nessuna chiamata IPC diretta</div>
              ) : (
                step.ipc.map((ipc, i) => <IPC_TAG key={i} {...ipc} />)
              )}
            </div>
            <div style={{ marginTop: 20, paddingTop: 16, borderTop: `1px solid ${C.line}`, display: "flex", gap: 16, flexWrap: "wrap" }}>
              {[["MQ", C.mq, "Message Queue"], ["SEM", C.sem, "Semaforo"], ["SHM", C.shm, "Shared Memory"]].map(([k, c, l]) => (
                <div key={k} style={{ display: "flex", alignItems: "center", gap: 6, fontSize: 11 }}>
                  <span style={{ padding: "2px 6px", borderRadius: 4, background: c + "22", color: c, border: `1px solid ${c}55`, fontFamily: "monospace", fontWeight: "bold" }}>{k}</span>
                  <span style={{ color: C.mut }}>{l}</span>
                </div>
              ))}
            </div>
          </div>
        </div>
      </div>

      {/* Controlli */}
      <div style={{ maxWidth: 940, margin: "20px auto", display: "flex", alignItems: "center", justifyContent: "center", gap: 12, flexShrink: 0 }}>
        <button onClick={() => { setPlaying(false); setActiveStep(s => Math.max(0, s - 1)); }} style={btnStyle(C.panel, C.mut)}>◀ PREV</button>
        <button onClick={() => setPlaying(p => !p)} style={btnStyle(playing ? C.err + "33" : C.ok + "22", playing ? C.err : C.ok, true)}>
          {playing ? "⏸ PAUSA" : "▶ PLAY"}
        </button>
        <button onClick={() => { setPlaying(false); setActiveStep(s => Math.min(STEPS.length - 1, s + 1)); }} style={btnStyle(C.panel, C.mut)}>NEXT ▶</button>
        <div style={{ display: "flex", alignItems: "center", gap: 8, marginLeft: 20 }}>
          <span style={{ fontSize: 12, color: C.dim, fontWeight: "bold" }}>VELOCITÀ</span>
          {[[3500, "SLOW"], [2200, "MED"], [900, "FAST"]].map(([v, l]) => (
            <button key={v} onClick={() => setSpeed(v)} style={btnStyle(speed === v ? C.line : "transparent", speed === v ? C.shm : C.mut)}>
              {l}
            </button>
          ))}
        </div>
      </div>

      {/* Esiti */}
      <div style={{ maxWidth: 940, margin: "10px auto", display: "grid", gridTemplateColumns: "1fr 1fr 1fr", gap: 16, flexShrink: 0 }}>
        {OUTCOMES.map(o => (
          <div key={o.id} style={{ background: C.card, border: `1px solid ${o.color}44`, borderRadius: 8, padding: "14px 18px" }}>
            <div style={{ fontSize: 12, letterSpacing: 2, color: o.color, marginBottom: 8, fontWeight: "bold" }}>● {o.label}</div>
            <div style={{ fontSize: 12, color: C.txt, lineHeight: 1.6 }}>{o.desc}</div>
          </div>
        ))}
      </div>

      {/* Flow Map Bottom */}
      <div style={{ maxWidth: 940, margin: "16px auto 0", background: C.card, border: `1px solid ${C.line}`, borderRadius: 10, padding: "18px 24px", flexShrink: 0 }}>
        <div style={{ fontSize: 12, letterSpacing: 2, color: C.mut, marginBottom: 14 }}>FLOW COMPLETO — click per navigare</div>
        <div style={{ display: "flex", flexWrap: "wrap", gap: 6, alignItems: "center" }}>
          {STEPS.map((s, i) => (
            <div key={s.id} style={{ display: "flex", alignItems: "center", gap: 6 }}>
              <button onClick={() => { setPlaying(false); setActiveStep(i); }}
                style={{
                  padding: "6px 10px", borderRadius: 6, cursor: "pointer",
                  background: i === activeStep ? s.color + "22" : "transparent",
                  border: `1px solid ${i === activeStep ? s.color : C.line}`,
                  color: i === activeStep ? s.color : C.mut,
                  fontSize: 11, fontFamily: "monospace", letterSpacing: 1, fontWeight: i === activeStep ? "bold" : "normal", transition: "all 0.2s",
                }}>
                {String(i + 1).padStart(2, "0")} {s.label}
              </button>
              {i < STEPS.length - 1 && (<span style={{ color: C.dim, fontSize: 14 }}>→</span>)}
            </div>
          ))}
        </div>
      </div>
    </div>
  );
}

function btnStyle(bg, color, isPlay = false) {
  return {
    background: bg, color, border: `1px solid ${color}55`,
    borderRadius: 6, padding: isPlay ? "8px 20px" : "8px 16px", cursor: "pointer",
    fontSize: isPlay ? 14 : 12, fontFamily: "monospace", letterSpacing: 1, fontWeight: "bold"
  };
}