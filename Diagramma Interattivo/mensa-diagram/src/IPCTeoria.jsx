import { useState } from "react";

// ─── Nuova Palette Luminosa ───────────────────────────────────────────────
const C = {
  bg:    "#050b14",
  panel: "#080f1c",
  card:  "#0c1828",
  line:  "#1e293b",
  mq:    "#f97316",
  sem:   "#a78bfa",
  shm:   "#22d3ee",
  ok:    "#4ade80",
  warn:  "#facc15",
  err:   "#f87171",
  txt:   "#cbd5e1",
  hi:    "#f8fafc",
  dim:   "#64748b",
  mut:   "#94a3b8",
};

const IPC_TYPES = [
  {
    id: "shm",
    title: "Shared Memory",
    subtitle: "shmget / shmat / shmdt / shmctl",
    color: C.shm,
    icon: "▣",
    tagline: "Il meccanismo IPC più veloce — memoria condivisa direttamente nello spazio di indirizzamento di più processi.",
    sections: [
      {
        heading: "Cos'è",
        body: `Una regione di memoria del kernel accessibile da più processi contemporaneamente. Non richiede copie dei dati tra kernel space e user space — i processi leggono e scrivono direttamente. È il mezzo IPC con la latenza più bassa, ma richiede sincronizzazione esplicita (nessun meccanismo built-in di mutua esclusione).`,
      },
      {
        heading: "Come funziona (System V)",
        body: `shmget(key, size, flags) → crea o ottiene un segmento, ritorna un shmid
shmat(shmid, NULL, flags) → mappa il segmento nello spazio di indirizzi del processo, ritorna un puntatore
shmdt(ptr) → rimuove la mappatura (il segmento rimane nel kernel)
shmctl(shmid, IPC_RMID, NULL) → distrugge il segmento

La chiave viene generata con ftok(path, id): combina l'inode del file e il byte id. Due processi con lo stesso path e lo stesso id ottengono la stessa key → accedono allo stesso segmento.

IPC_CREAT | IPC_EXCL: crea solo se non esiste — rileva conflitti.
IPC_CREAT senza IPC_EXCL: crea o ottieni — non sicuro per l'inizializzazione.`,
      },
      {
        heading: "Nel progetto — 4 segmenti",
        body: `shmem_stat      → struct Statistiche  (aggiornata da operatori e utenti)
shmem_stazioni  → Stazione[4]        (piatti, quantità, prezzi — scritta da responsabile+operatori, letta da utenti in RO)
shmem_par_aux   → AuxParams          (n_nano_secs, discount, nof_pause — scritta 1 volta, letta da tutti in RO)
shmem_sim_status → int stato          (INIT→START_DAY→OPEN→CLOSE→END_DAY→END_SIM)

Ogni segmento include un mutex interno creato con key_id+100.
I processi read-only usano shmat(..., SHM_RDONLY) — il SO protegge da scritture accidentali.`,
      },
      {
        heading: "Pattern di accesso nel progetto",
        body: `ATOMICO — per valori singoli:
  sem_lock → memcpy(dest, segment) → sem_release
  Usato da: lettura stato, lettura par_aux

MULTI-STEP — per read-modify-write:
  sem_lock → memcpy(locale, segment)     [mutex acquisito]
  [ elaborazione sui dati locali ]
  memcpy(segment, locale) → sem_release  [mutex rilasciato]
  Usato da: refill stazioni, aggiornamento statistiche, conteggio piatti avanzati`,
      },
    ],
    syscalls: ["shmget", "shmat", "shmdt", "shmctl", "ftok"],
    inProject: ["shmem_stat", "shmem_stazioni", "shmem_par_aux", "shmem_sim_status"],
  },
  {
    id: "sem",
    title: "Semafori",
    subtitle: "semget / semop / semctl",
    color: C.sem,
    icon: "◉",
    tagline: "Contatori interi del kernel per sincronizzare l'accesso a risorse condivise tra processi.",
    sections: [
      {
        heading: "Cos'è",
        body: `Un semaforo è un intero non negativo gestito dal kernel con due operazioni atomiche fondamentali: P (wait/lock, decrementa — si blocca se il valore è 0) e V (signal/release, incrementa — sblocca chi aspetta).

System V usa i semaphore set: un array di semafori identificato da un unico semid. Ogni operazione su semop può modificare più semafori del set in un'unica chiamata atomica.`,
      },
      {
        heading: "Come funziona (System V)",
        body: `semget(key, n_sems, flags) → crea/ottiene un set di n_sems semafori, ritorna semid
semop(semid, struct sembuf[], nsops) → esegue le operazioni

struct sembuf {
  unsigned short sem_num;  // indice nel set
  short          sem_op;   // +1=release, -1=lock, 0=wait_zero
  short          sem_flg;  // IPC_NOWAIT, SEM_UNDO
}

semctl(semid, sem_num, SETVAL, val) → imposta il valore di un semaforo
semctl(semid, sem_num, GETVAL)      → legge il valore
semctl(semid, 0, IPC_RMID)         → distrugge il set

IPC_NOWAIT: sem_op < 0 e valore = 0 → EAGAIN invece di bloccarsi.
SEM_UNDO: il kernel ripristina automaticamente il valore se il processo termina inaspettatamente.`,
      },
      {
        heading: "Nel progetto — i set utilizzati",
        body: `sem_sim_status [3 sem]   — IDX_OPERATORI, IDX_UTENTI, IDX_TERMINALI
                                Responsabile: set_value(N). Figli: lock(-1) per aspettare il cambio stato.

sem_ctrl [3 set]         — ctrl_operatori, ctrl_utenti, ctrl_terminali
                                Responsabile: set_value(N) poi wait_zero(timeout 5s).
                                Figli: lock(-1) a init e a terminazione.

sem_seats[4]             — un sem per postazione lavoro di ogni stazione (1=libero, 0=occupato)
sem_srvc[4]              — barriera operatore→utente: operatore fa release dopo il servizio, utente fa lock

sem_mutex/count/wait_groups[MAX_GROUPS] — barriera a 3 semafori per i gruppi di utenti

sem_misc                 — sem_stdout (mutex log), sem_ticket_utenti, sem_tavoli, count_wt_operatori[4]`,
      },
      {
        heading: "Usi semantici nel progetto",
        body: `MUTEX (valore iniziale = 1): sem_lock acquisisce, sem_release rilascia.
  → sem_stdout, sem_mutex_groups

COUNTING SEMAPHORE: contatore di risorse disponibili.
  → sem_tavoli (posti liberi), sem_ticket_utenti (1 timbratrice)

COUNTDOWN LATCH: N figli fanno lock(-1), master aspetta wait_zero(0).
  → sem_ctrl_operatori/utenti/terminali

BROADCAST: responsabile fa set_value(N), N processi fanno ciascuno lock(-1).
  → sem_sim_status per i cambi di stato

BARRIERA: N partecipanti decrementano un contatore, wait_zero aspetta lo zero.
  → sem_wait_groups per sincronizzare i gruppi di utenti`,
      },
    ],
    syscalls: ["semget", "semop", "semctl", "ftok"],
    inProject: ["sem_sim_status", "sem_ctrl ×3", "sem_seats[4]", "sem_srvc[4]", "sem_groups ×3", "sem_misc"],
  },
  {
    id: "mq",
    title: "Code di Messaggi",
    subtitle: "msgget / msgsnd / msgrcv / msgctl",
    color: C.mq,
    icon: "◈",
    tagline: "Code FIFO del kernel con priorità basata sul campo type — ogni messaggio contiene un tipo e un payload opaco.",
    sections: [
      {
        heading: "Cos'è",
        body: `Una coda di messaggi persistente nel kernel. I messaggi vengono inviati con msgsnd e ricevuti con msgrcv. A differenza delle pipe (byte stream), ogni messaggio è un'unità discreta con un tipo intero associato.

Il campo type consente il routing selettivo: un processo può ricevere solo messaggi di un certo tipo, o ricevere il messaggio con tipo più basso tra quelli presenti (priorità). La coda persiste nel kernel anche dopo la terminazione dei processi che la usano.`,
      },
      {
        heading: "Come funziona (System V)",
        body: `msgget(key, flags) → crea/ottiene una coda, ritorna msqid

struct msgbuf {
  long   mtype;    // > 0, obbligatorio come primo campo
  char   mtext[];  // payload arbitrario
}

msgsnd(msqid, &msg, size, flags)        → invia (size = dimensione del payload, non della struct)
msgrcv(msqid, &msg, size, type, flags)  → riceve con semantica del type:
  type > 0  → riceve esattamente quel tipo
  type < 0  → riceve il messaggio con tipo più basso ≤ |type| (PRIORITÀ)
  type = 0  → riceve il primo messaggio qualsiasi

IPC_NOWAIT: non bloccarsi — ENOMSG se coda vuota
MSG_NOERROR: tronca il messaggio se supera size (invece di fallire)

msgctl(msqid, IPC_STAT, &buf) → legge info (include msg_qnum: numero messaggi in coda)
msgctl(msqid, IPC_RMID, NULL) → distrugge la coda`,
      },
      {
        heading: "Nel progetto — 12 code",
        body: `mq_comm_resp              — MCP bidirezionale (figli → resp + resp → figli)
mq_assign_operatori       — OSP bidirezionale (resp → opr + opr → resp)
mq_srvc_utenti[4]         — SIP per ogni stazione (utenti → operatori + risposte)
mq_seats_operatori[4]     — WNP notifiche posto libero tra operatori
mq_ticket_utenti          — SIP timbratrice (utenti → terminale)
mq_tavoli                 — SIP tavoli (utenti → terminale)`,
      },
      {
        heading: "Routing via type nel progetto",
        body: `INDIRIZZO DIRETTO (type = PID del destinatario):
  Il responsabile risponde con type=PID_richiedente. Il richiedente legge con msgrcv(id, getpid(), ...).
  Permette richiesta-risposta su coda singola senza interferenze tra processi.

PRIORITÀ (type negativo):
  mqueue_receive(id, -SIP_TYP_PROC_WAIT) → riceve in ordine di priorità:
  INT_SRVC(0xF9) > COMM_DISRD(0xFA) > PROC_RETR(0xFB) > PROC_WAIT(0xFC)
  Segnali di chiusura vengono processati prima delle richieste normali.

msg_qnum per decisioni:
  L'utente legge msgctl(IPC_STAT).msg_qnum su ogni stazione per scegliere la coda più corta.`,
      },
    ],
    syscalls: ["msgget", "msgsnd", "msgrcv", "msgctl", "ftok"],
    inProject: ["mq_comm_resp", "mq_assign_opr", "mq_srvc[4]", "mq_seats[4]", "mq_ticket", "mq_tavoli"],
  },
];

const COMPARISON = [
  { prop: "Velocità",      shm: "★★★ massima",     sem: "★★ media",       mq: "★★ media" },
  { prop: "Sincronizzaz.", shm: "manuale (mutex)",  sem: "built-in",       mq: "FIFO + type" },
  { prop: "Dati",          shm: "qualsiasi struct", sem: "solo un intero", mq: "payload + type" },
  { prop: "Persistenza",   shm: "fino a shmctl RMID", sem: "fino a semctl RMID", mq: "fino a msgctl RMID" },
  { prop: "Blocco",        shm: "no (tramite sem)", sem: "sem_op = 0 o -1", mq: "msgrcv bloccante" },
  { prop: "Priorità",      shm: "no",              sem: "no",             mq: "sì (type < 0)" },
  { prop: "N destinatari", shm: "broadcast by design", sem: "set_value(N)", mq: "1 ricevitore per msg" },
];

const LIFECYCLE = [
  { step: "1. Genera chiave", code: "ftok(path, id)", note: "stesso path+id → stessa key su ogni processo" },
  { step: "2. Crea risorsa", code: "_create(IPC_CREAT|IPC_EXCL)", note: "solo il responsabile, all'avvio" },
  { step: "3. Accedi",       code: "_get(...)",                  note: "tutti gli altri processi con _get" },
  { step: "4. Usa",          code: "read/write/send/recv/lock",  note: "durante la simulazione" },
  { step: "5. Distruggi",    code: "IPC_RMID via atexit()",      note: "solo il responsabile, all'uscita" },
];

function TypeCard({ ipc, isActive, onClick }) {
  return (
    <button onClick={onClick} style={{
      flex: 1, padding: "18px 20px", cursor: "pointer",
      background: isActive ? ipc.color + "18" : C.card,
      border: `2px solid ${isActive ? ipc.color : C.line}`,
      borderRadius: 10, textAlign: "left",
      transition: "all 0.2s",
      boxShadow: isActive ? `0 0 16px ${ipc.color}22` : "none",
    }}>
      <div style={{ fontSize: 26, color: ipc.color, marginBottom: 8 }}>{ipc.icon}</div>
      <div style={{ fontSize: 16, color: ipc.color, letterSpacing: 2, fontWeight: "bold", marginBottom: 6 }}>
        {ipc.title}
      </div>
      <div style={{ fontSize: 12, color: C.mut, fontFamily: "monospace" }}>{ipc.subtitle}</div>
    </button>
  );
}

export default function IPCTeoria() {
  const [active, setActive] = useState(0);
  const [openSec, setOpenSec] = useState({ 0: true, 1: true });

  const ipc = IPC_TYPES[active];
  const toggleSec = (i) => setOpenSec(m => ({ ...m, [i]: !m[i] }));

  return (
    <div style={{
      width: '100%', height: '100%',
      background: C.bg, padding: "20px",
      fontFamily: "'Courier New', Courier, monospace",
      boxSizing: "border-box", overflowY: "auto", 
      display: "flex", flexDirection: "column"
    }}>
      {/* header */}
      <div style={{ textAlign: "center", marginBottom: 24, flexShrink: 0 }}>
        <div style={{ fontSize: 13, letterSpacing: 4, color: C.mut, marginBottom: 6 }}>
          SIMULAZIONE MENSA — THEORY
        </div>
        <div style={{ fontSize: 18, letterSpacing: 2, color: C.hi, fontWeight: "bold" }}>
          IPC SYSTEM V — RIFERIMENTO
        </div>
        <div style={{ fontSize: 12, color: C.dim, marginTop: 8 }}>
          Inter-Process Communication · risorse persistenti nel kernel identificate da una chiave intera
        </div>
      </div>

      <div style={{ flex: 1 }}>
        {/* selettore tipo */}
        <div style={{ maxWidth: 940, margin: "0 auto 24px", display: "flex", gap: 14 }}>
          {IPC_TYPES.map((ipc, i) => (
            <TypeCard key={ipc.id} ipc={ipc} isActive={active === i} onClick={() => { setActive(i); setOpenSec({ 0: true, 1: true }); }} />
          ))}
        </div>

        {/* tagline */}
        <div style={{
          maxWidth: 940, margin: "0 auto 20px",
          padding: "16px 20px",
          background: ipc.color + "0d", border: `1px solid ${ipc.color}33`,
          borderRadius: 8, fontSize: 14, color: ipc.color, lineHeight: 1.7,
        }}>
          <span style={{ color: C.mut }}>▸ </span>{ipc.tagline}
        </div>

        {/* sezioni accordion */}
        <div style={{ maxWidth: 940, margin: "0 auto 24px" }}>
          {ipc.sections.map((sec, i) => (
            <div key={i} style={{
              border: `1px solid ${openSec[i] ? ipc.color + "33" : C.line}`,
              borderRadius: 8, marginBottom: 10, overflow: "hidden",
              transition: "border-color 0.2s",
            }}>
              <button onClick={() => toggleSec(i)} style={{
                width: "100%", display: "flex", justifyContent: "space-between",
                alignItems: "center", padding: "14px 20px",
                background: openSec[i] ? ipc.color + "0d" : "transparent",
                border: "none", cursor: "pointer", transition: "background 0.2s",
              }}>
                <span style={{ fontSize: 14, color: ipc.color, letterSpacing: 1, fontWeight: "bold" }}>
                  {sec.heading}
                </span>
                <span style={{ color: C.mut, fontSize: 14 }}>{openSec[i] ? "▲" : "▼"}</span>
              </button>
              {openSec[i] && (
                <div style={{ padding: "16px 20px 20px", borderTop: `1px solid ${C.line}`, background: C.panel }}>
                  <pre style={{
                    margin: 0, fontSize: 13, color: C.txt,
                    lineHeight: 1.85, whiteSpace: "pre-wrap",
                    fontFamily: "'Courier New', monospace",
                  }}>{sec.body}</pre>
                </div>
              )}
            </div>
          ))}
        </div>

        {/* syscalls + risorse nel progetto */}
        <div style={{ maxWidth: 940, margin: "0 auto 24px", display: "grid", gridTemplateColumns: "1fr 1fr", gap: 16 }}>
          <div style={{ background: C.card, border: `1px solid ${C.line}`, borderRadius: 8, padding: "18px 20px" }}>
            <div style={{ fontSize: 11, color: C.dim, letterSpacing: 2, marginBottom: 14, fontWeight: "bold" }}>SYSCALL PRINCIPALI</div>
            {ipc.syscalls.map(s => (
              <div key={s} style={{
                fontSize: 14, fontFamily: "monospace", color: ipc.color,
                padding: "6px 0", borderBottom: `1px solid ${C.line}`, fontWeight: "bold"
              }}>{s}()</div>
            ))}
          </div>
          <div style={{ background: C.card, border: `1px solid ${C.line}`, borderRadius: 8, padding: "18px 20px" }}>
            <div style={{ fontSize: 11, color: C.dim, letterSpacing: 2, marginBottom: 14, fontWeight: "bold" }}>NEL PROGETTO</div>
            {ipc.inProject.map(r => (
              <div key={r} style={{
                fontSize: 13, fontFamily: "monospace", color: C.txt,
                padding: "6px 0", borderBottom: `1px solid ${C.line}`,
              }}>{r}</div>
            ))}
          </div>
        </div>

        {/* lifecycle comune */}
        <div style={{ maxWidth: 940, margin: "0 auto 24px" }}>
          <div style={{ fontSize: 11, color: C.dim, letterSpacing: 2, marginBottom: 12, fontWeight: "bold" }}>
            CICLO DI VITA — COMUNE A TUTTI GLI IPC SYSTEM V
          </div>
          <div style={{ display: "flex", gap: 0, overflow: "hidden", borderRadius: 8, border: `1px solid ${C.line}` }}>
            {LIFECYCLE.map((l, i) => (
              <div key={i} style={{
                flex: 1, padding: "16px 14px", textAlign: "center",
                background: i % 2 === 0 ? C.card : C.panel,
                borderRight: i < LIFECYCLE.length - 1 ? `1px solid ${C.line}` : "none",
              }}>
                <div style={{ fontSize: 11, color: C.mut, marginBottom: 8, fontWeight: "bold" }}>{l.step}</div>
                <div style={{ fontSize: 12, color: C.ok, fontFamily: "monospace", marginBottom: 8, wordBreak: "break-all", fontWeight: "bold" }}>{l.code}</div>
                <div style={{ fontSize: 11, color: C.dim, lineHeight: 1.5 }}>{l.note}</div>
              </div>
            ))}
          </div>
        </div>

        {/* tabella comparativa */}
        <div style={{ maxWidth: 940, margin: "0 auto 20px" }}>
          <div style={{ fontSize: 11, color: C.dim, letterSpacing: 2, marginBottom: 12, fontWeight: "bold" }}>
            CONFRONTO TRA I TRE MECCANISMI
          </div>
          <div style={{ border: `1px solid ${C.line}`, borderRadius: 8, overflow: "hidden" }}>
            <div style={{ display: "grid", gridTemplateColumns: "1.2fr 1fr 1fr 1fr", background: C.panel, borderBottom: `1px solid ${C.line}` }}>
              {["PROPRIETÀ", "SHARED MEM", "SEMAFORI", "MSG QUEUE"].map((h, i) => (
                <div key={h} style={{
                  padding: "12px 16px", fontSize: 11, letterSpacing: 1, fontWeight: "bold",
                  color: i === 0 ? C.mut : [C.shm, C.sem, C.mq][i - 1],
                  borderRight: i < 3 ? `1px solid ${C.line}` : "none",
                }}>{h}</div>
              ))}
            </div>
            {COMPARISON.map((row, i) => (
              <div key={i} style={{
                display: "grid", gridTemplateColumns: "1.2fr 1fr 1fr 1fr",
                background: i % 2 === 0 ? C.card : C.panel,
                borderBottom: i < COMPARISON.length - 1 ? `1px solid ${C.line}` : "none",
              }}>
                <div style={{ padding: "10px 16px", fontSize: 12, color: C.txt, borderRight: `1px solid ${C.line}` }}>{row.prop}</div>
                <div style={{ padding: "10px 16px", fontSize: 12, color: C.shm + "ee", fontFamily: "monospace", borderRight: `1px solid ${C.line}` }}>{row.shm}</div>
                <div style={{ padding: "10px 16px", fontSize: 12, color: C.sem + "ee", fontFamily: "monospace", borderRight: `1px solid ${C.line}` }}>{row.sem}</div>
                <div style={{ padding: "10px 16px", fontSize: 12, color: C.mq + "ee", fontFamily: "monospace" }}>{row.mq}</div>
              </div>
            ))}
          </div>
        </div>
      </div>
    </div>
  );
}