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
  pipe:  "#f472b6", 
  sig:   "#ef4444", 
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

La chiave viene generata con ftok(). Due processi che usano lo stesso ID ottengono la stessa key → accedono allo stesso segmento.

IPC_CREAT | IPC_EXCL: crea solo se non esiste — rileva conflitti.
IPC_CREAT senza IPC_EXCL: crea o ottieni — non sicuro per l'inizializzazione.`,
      },
      {
        heading: "Nel progetto — 4 segmenti",
        body: `shmem_stat      → struct Statistiche  (aggiornata da operatori e utenti)
shmem_stazioni  → Stazione[4]        (piatti, quantità, prezzi — RO per utenti)
shmem_par_aux   → AuxParams          (n_nano_secs, discount, nof_pause — RO per tutti)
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
  Usato da: refill stazioni, aggiornamento statistiche`,
      },
    ],
    syscalls: ["shmget", "shmat", "shmdt", "shmctl"],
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
semctl(semid, 0, IPC_RMID)         → distrugge il set

IPC_NOWAIT: sem_op < 0 e valore = 0 → EAGAIN invece di bloccarsi.`,
      },
      {
        heading: "Nel progetto — i set utilizzati",
        body: `sem_sim_status [3 sem]   — IDX_OPERATORI, IDX_UTENTI, IDX_TERMINALI
                                Responsabile: set_value(N). Figli: lock(-1) per aspettare il cambio stato.

sem_ctrl [3 set]         — ctrl_operatori, ctrl_utenti, ctrl_terminali
                                Responsabile: set_value(N) poi wait_zero(timeout 5s).
                                Figli: lock(-1) a init e a terminazione.

sem_seats[4]             — un sem per postazione lavoro (1=libero, 0=occupato)
sem_srvc[4]              — barriera operatore→utente: operatore fa release, utente fa lock
sem_mutex/count/wait_groups[MAX_GROUPS] — barriera per i gruppi di utenti
sem_misc                 — stdout, ticket_utenti, tavoli, count_wt_operatori`,
      },
    ],
    syscalls: ["semget", "semop", "semctl"],
    inProject: ["sem_sim_status", "sem_ctrl ×3", "sem_seats[4]", "sem_srvc[4]", "sem_groups ×3", "sem_misc"],
  },
  {
    id: "mq",
    title: "Code di Messaggi",
    subtitle: "msgget / msgsnd / msgrcv / msgctl",
    color: C.mq,
    icon: "◈",
    tagline: "Code FIFO del kernel con priorità basata sul campo type — ogni messaggio è tipizzato.",
    sections: [
      {
        heading: "Cos'è",
        body: `Una coda di messaggi persistente nel kernel. I messaggi vengono inviati con msgsnd e ricevuti con msgrcv. A differenza delle pipe (byte stream), ogni messaggio è un'unità discreta con un tipo intero associato.

Il campo type consente il routing selettivo o l'uso di priorità. La coda persiste nel kernel anche dopo la terminazione dei processi che la usano.`,
      },
      {
        heading: "Come funziona (System V)",
        body: `msgget(key, flags) → crea/ottiene una coda, ritorna msqid

struct msgbuf {
  long   mtype;    // > 0, obbligatorio come primo campo
  char   mtext[];  // payload arbitrario
}

msgsnd(msqid, &msg, size, flags)        → invia
msgrcv(msqid, &msg, size, type, flags)  → riceve con semantica del type:
  type > 0  → riceve esattamente quel tipo
  type < 0  → riceve il messaggio con tipo più basso ≤ |type| (PRIORITÀ)
  type = 0  → riceve il primo messaggio qualsiasi

msgctl(msqid, IPC_STAT, &buf) → legge info (include msg_qnum: msg in coda)
msgctl(msqid, IPC_RMID, NULL) → distrugge la coda`,
      },
      {
        heading: "Routing via type nel progetto",
        body: `INDIRIZZO DIRETTO (type = PID del destinatario):
  Il responsabile risponde con type=PID_richiedente. Il richiedente legge con msgrcv(id, getpid(), ...).

PRIORITÀ (type negativo):
  mqueue_receive(id, -SIP_TYP_PROC_WAIT) → riceve in ordine di priorità:
  INT_SRVC(0xF9) > COMM_DISRD(0xFA) > PROC_RETR(0xFB) > PROC_WAIT(0xFC)
  Segnali di chiusura vengono processati prima delle richieste normali.

msg_qnum per decisioni:
  L'utente legge msgctl(IPC_STAT).msg_qnum su ogni stazione per scegliere la coda più corta.`,
      },
    ],
    syscalls: ["msgget", "msgsnd", "msgrcv", "msgctl"],
    inProject: ["mq_comm_resp", "mq_assign_opr", "mq_srvc[4]", "mq_seats[4]", "mq_ticket", "mq_tavoli"],
  },
  {
    id: "pipe",
    title: "Pipes & FIFO (Non usati)",
    subtitle: "pipe / mkfifo / read / write",
    color: C.pipe,
    icon: "┋",
    tagline: "Flusso di byte unidirezionale senza confini di messaggio, il più antico meccanismo IPC di UNIX.",
    sections: [
      {
        heading: "Cos'è",
        body: `Un canale di comunicazione strettamente FIFO gestito dal kernel a cui i processi accedono tramite file descriptor normali. È uno stream continuo: chi legge non sa quanti byte sono stati scritti in una singola operazione (non ci sono "messaggi" separati).

Ne esistono due tipi:
• Anonymous Pipe: Esistono solo in RAM. Possono essere usate SOLO tra processi imparentati (es. padre-figlio).
• Named Pipe (FIFO): Hanno una entry nel file system. Possono essere usate da processi qualsiasi.`,
      },
      {
        heading: "Come funziona",
        body: `Pipes anonime:
int fd[2];
pipe(fd); // fd[0] = LEGGERE, fd[1] = SCRIVERE
Di solito si fa fork() subito dopo, e ogni processo chiude l'estremità che non usa per formare un canale a senso unico.

Named Pipes (FIFO):
mkfifo("mio_file_fifo", 0666);
fd = open("mio_file_fifo", O_RDONLY); // Si blocca finché qualcuno non apre in scrittura!

Lettura/Scrittura:
Si usano le normali read() e write(). Se pipe vuota, read() si blocca. Se pipe piena (buffer kernel), write() si blocca.`,
      },
      {
        heading: "Nel progetto",
        body: `NON UTILIZZATE. 

Le pipe non supportano la priorità (type negativo delle MQ) e trasmettono un flusso di byte continuo, rendendo complesso separare messaggi di dimensione variabile inviati da mittenti multipli. Nel nostro progetto, dovendo smistare richieste con priorità (es. interruzioni prima delle richieste utente) tra processi multipli, le Code di Messaggi System V sono lo strumento ideale.`,
      },
    ],
    syscalls: ["pipe", "mkfifo", "read", "write", "close"],
    inProject: ["Nessuna", "(Non adatte a routing multi-client e priorità)"],
  },
  {
    id: "sig",
    title: "Segnali (Scartati)",
    subtitle: "kill / sigaction / pause",
    color: C.sig,
    icon: "⚠",
    tagline: "Interrupt software asincroni. Inizialmente usati per notificare i cambi di stato, sono stati scartati in fase di refactoring.",
    sections: [
      {
        heading: "Cosa sono e come funzionavano",
        body: `I segnali sono notifiche asincrone inviate a un processo (es. SIGUSR1, SIGINT). Quando un segnale arriva, il processo interrompe istantaneamente ciò che sta eseguendo per lanciare una funzione dedicata, chiamata "Signal Handler" (impostata tramite sigaction).
        
Nella prima implementazione del progetto, il Responsabile usava i segnali per comunicare ai processi figli che lo stato della simulazione era cambiato (es. da OPEN a CLOSE).`,
      },
      {
        heading: "I Problemi: Perché li abbiamo rimossi?",
        body: `La natura asincrona dei segnali ha generato problemi architetturali insormontabili per una simulazione complessa:

1. INTERRUZIONE DELLE SYSTEM CALL (EINTR):
   Se un processo (es. l'utente) è in attesa bloccante su un semaforo o su una coda (msgrcv), l'arrivo di un segnale sblocca forzatamente la funzione, facendola fallire con l'errore EINTR. Gestire il riavvio manuale di tutte le system call interrotte complicava enormemente il codice.

2. RACE CONDITIONS & SINCRONIZZAZIONE:
   I segnali potevano arrivare in momenti critici (es. mentre un operatore stava calcolando il resto alla cassa), sovrascrivendo variabili globali e rompendo la logica di business.

3. CONTEGGI INAFFIDABILI:
   Interrompendo le operazioni asincronamente, risultava impossibile per il Responsabile calcolare con precisione gli utenti in attesa nelle code messaggi al momento della chiusura.`,
      },
      {
        heading: "La Soluzione Adottata",
        body: `Abbiamo ristrutturato l'architettura passando a un modello Deterministico e Sincrono:

Invece di subire "interruzioni" esterne, i processi ora verificano i cambi di stato in modo controllato. Il Responsabile sblocca i processi "in blocco" usando un broadcast sui Semafori (es. sem_sim_status). 
I processi figli, appena svegliati o prima di compiere azioni critiche, leggono proattivamente lo stato dalla Shared Memory, evitando le criticità dei segnali.`,
      },
    ],
    syscalls: ["kill", "sigaction", "sigprocmask", "pause"],
    inProject: ["Solo Terminazione", "SIGINT / SIGTERM usati dal main solo per l'atexit."],
  },
];

const COMPARISON = [
  { prop: "Velocità",      shm: "★★★ max",     sem: "★★ med",        mq: "★★ med",        pipe: "★★ med",        sig: "★★★ max (interrupt)" },
  { prop: "Sincronizzaz.", shm: "manuale (sem)",sem: "built-in",      mq: "FIFO + type",   pipe: "FIFO bloccante",sig: "Asincrona (Handler)" },
  { prop: "Tipo Dati",     shm: "qualsiasi",    sem: "intero (0+)",   mq: "payload+type",  pipe: "byte stream",   sig: "Solo num. segnale" },
  { prop: "Persistenza",   shm: "fino a RMID",  sem: "fino a RMID",   mq: "fino a RMID",   pipe: "RAM / File",    sig: "Perso se ignorato" },
  { prop: "Blocco",        shm: "no (via sem)", sem: "wait se = 0",   mq: "su coda vuota", pipe: "su empty/full", sig: "Interrompe (EINTR)" },
  { prop: "Destinatari",   shm: "molti",        sem: "molti",         mq: "1 recv x msg",  pipe: "1 recv x byte", sig: "1 PID / Process Grp." },
];

const LIFECYCLE = [
  { step: "1. Genera",     code: "ftok()",                 note: "stesso path+id → stessa key" },
  { step: "2. Crea",       code: "_create(IPC_CREAT)",     note: "solo il master, all'avvio" },
  { step: "3. Accedi",     code: "_get(...)",              note: "gli altri processi si agganciano" },
  { step: "4. Usa",        code: "read/write/send/lock",   note: "operazioni di simulazione" },
  { step: "5. Distruggi",  code: "IPC_RMID",               note: "solo il master, in atexit()" },
];

function TypeCard({ ipc, isActive, onClick }) {
  return (
    <button onClick={onClick} style={{
      flex: 1, padding: "14px 16px", cursor: "pointer",
      background: isActive ? ipc.color + "18" : C.card,
      border: `2px solid ${isActive ? ipc.color : C.line}`,
      borderRadius: 10, textAlign: "left",
      transition: "all 0.2s",
      boxShadow: isActive ? `0 0 16px ${ipc.color}22` : "none",
      minWidth: "160px", 
    }}>
      <div style={{ fontSize: 26, color: ipc.color, marginBottom: 6 }}>{ipc.icon}</div>
      <div style={{ fontSize: 13, color: ipc.color, letterSpacing: 1, fontWeight: "bold", marginBottom: 4 }}>
        {ipc.title}
      </div>
      <div style={{ fontSize: 10, color: C.mut, fontFamily: "monospace" }}>{ipc.subtitle}</div>
    </button>
  );
}

export default function IPCTeoria() {
  const [active, setActive] = useState(0);
  const [openSec, setOpenSec] = useState({ 0: true, 1: true, 2: true });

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
          IPC SYSTEM V & SEGNALI
        </div>
        <div style={{ fontSize: 12, color: C.dim, marginTop: 8 }}>
          Riferimento teorico ai meccanismi di Inter-Process Communication e scelte architetturali
        </div>
      </div>

      <div style={{ flex: 1 }}>
        {/* selettore tipo (5 elementi) */}
        <div style={{ maxWidth: 940, margin: "0 auto 24px", display: "flex", flexWrap: "wrap", gap: 10 }}>
          {IPC_TYPES.map((ipc, i) => (
            <TypeCard key={ipc.id} ipc={ipc} isActive={active === i} onClick={() => { setActive(i); setOpenSec({ 0: true, 1: true, 2: true }); }} />
          ))}
        </div>

        {/* tagline */}
        <div style={{
          maxWidth: 940, margin: "0 auto 20px", padding: "16px 20px",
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
              borderRadius: 8, marginBottom: 10, overflow: "hidden", transition: "border-color 0.2s",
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
                    margin: 0, fontSize: 13, color: C.txt, lineHeight: 1.85,
                    whiteSpace: "pre-wrap", fontFamily: "'Courier New', monospace",
                  }}>{sec.body}</pre>
                </div>
              )}
            </div>
          ))}
        </div>

        {/* syscalls + risorse nel progetto */}
        <div style={{ maxWidth: 940, margin: "0 auto 32px", display: "grid", gridTemplateColumns: "1fr 1fr", gap: 16 }}>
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

        {/* ---------------- SEZIONE: FLAGS E NOWAIT (VISIBILE SOLO IN SEMAFORI) ---------------- */}
        {ipc.id === "sem" && (
          <div style={{ maxWidth: 940, margin: "0 auto 32px", background: C.card, border: `1px solid ${C.line}`, borderRadius: 10, overflow: "hidden" }}>
            <div style={{ padding: "16px 20px", background: C.panel, borderBottom: `1px solid ${C.line}` }}>
              <div style={{ fontSize: 14, color: C.hi, fontWeight: "bold", letterSpacing: 1 }}>
                I Flags Comuni e il dilemma del blocco: <span style={{ color: C.warn, fontFamily: "monospace" }}>Wait vs No-Wait</span>
              </div>
            </div>
            <div style={{ padding: "18px 20px", display: "flex", flexDirection: "column", gap: 20 }}>
              
              {/* Blocco 1: Creazione */}
              <div>
                <div style={{ fontSize: 13, color: C.shm, fontWeight: "bold", marginBottom: 8 }}>1. Flags di Creazione e Controllo</div>
                <ul style={{ margin: 0, paddingLeft: 20, color: C.txt, fontSize: 13, lineHeight: 1.7 }}>
                  <li><code style={{ color: C.hi, background: C.bg, padding: "2px 6px", borderRadius: 4 }}>IPC_CREAT</code>: Chiede al kernel di creare la risorsa se non esiste. Se esiste già, si aggancia semplicemente ad essa.</li>
                  <li><code style={{ color: C.hi, background: C.bg, padding: "2px 6px", borderRadius: 4 }}>IPC_EXCL</code>: Usato sempre insieme a IPC_CREAT. Fa in modo che la chiamata <strong>fallisca</strong> se la risorsa esiste già. È fondamentale per il <em>Responsabile</em> per evitare di sovrascrivere o agganciarsi a risorse rimaste appese da simulazioni crashate.</li>
                  <li><code style={{ color: C.hi, background: C.bg, padding: "2px 6px", borderRadius: 4 }}>IPC_RMID</code>: Rimuove la risorsa dal sistema (usato nelle chiamate <code>msgctl</code>, <code>semctl</code>, <code>shmctl</code> a fine simulazione).</li>
                </ul>
              </div>

              {/* Blocco 2: Nowait vs Wait */}
              <div>
                <div style={{ fontSize: 13, color: C.sem, fontWeight: "bold", marginBottom: 8 }}>2. Modalità di Esecuzione: Bloccante (Default) vs IPC_NOWAIT</div>
                <div style={{ fontSize: 13, color: C.txt, lineHeight: 1.6, marginBottom: 12 }}>
                  Di default, se un processo cerca di consumare una risorsa non disponibile (es. decrementare un semaforo che vale 0, o leggere da una coda vuota), il kernel lo <strong>addormenta</strong> in attesa. L'uso di <code style={{ color: C.warn, background: C.bg, padding: "2px 6px", borderRadius: 4 }}>IPC_NOWAIT</code> cambia radicalmente questo comportamento.
                </div>

                <div style={{ display: "flex", gap: 16, alignItems: "stretch" }}>
                  {/* Semaforo Bloccante */}
                  <div style={{ flex: 1, padding: "16px", background: C.panel, borderRadius: 8, border: `1px solid ${C.err}55` }}>
                    <div style={{ color: C.err, fontSize: 13, fontWeight: "bold", marginBottom: 8 }}>Comportamento Bloccante (Wait)</div>
                    <div style={{ color: C.mut, fontSize: 12, lineHeight: 1.6 }}>
                      Se fai <code>sem_op = -1</code> su un semaforo a 0, il kernel ferma l'esecuzione del tuo processo. Il processo viene spostato in una coda di attesa e non consuma più CPU. Verrà risvegliato <strong>solo</strong> quando un altro processo farà una release (+1) su quel semaforo.
                      <br/><br/>
                      <em>Es. nel progetto: Gli utenti si bloccano sulla <code>TIMBRATRICE</code> finché non risponde.</em>
                    </div>
                  </div>
                  {/* Semaforo Non Bloccante */}
                  <div style={{ flex: 1, padding: "16px", background: C.panel, borderRadius: 8, border: `1px solid ${C.warn}66` }}>
                    <div style={{ color: C.warn, fontSize: 13, fontWeight: "bold", marginBottom: 8 }}>Comportamento Non Bloccante (No-Wait)</div>
                    <div style={{ color: C.mut, fontSize: 12, lineHeight: 1.6 }}>
                      Aggiungendo il flag <code>IPC_NOWAIT</code>, se il semaforo vale 0 la funzione <strong>fallisce immediatamente</strong> ritornando <code>-1</code> e impostando l'errore <code>EAGAIN</code>. Il processo non si ferma e il tuo codice può decidere cosa fare (provare un'altra opzione, annullare l'azione).
                      <br/><br/>
                      <em>Es. nel progetto: L'operatore cerca una postazione vuota con <code>sem_lock_nowait</code>. Se fallisce, passa al posto successivo senza bloccarsi.</em>
                    </div>
                  </div>
                </div>
              </div>

            </div>
          </div>
        )}
        {/* ----------------------------------------------------------------------------- */}

        {/* ---------------- SEZIONE FTOK ---------------- */}
        <div style={{ maxWidth: 940, margin: "0 auto 32px", background: C.card, border: `1px solid ${C.line}`, borderRadius: 10, overflow: "hidden" }}>
          <div style={{ padding: "16px 20px", background: C.panel, borderBottom: `1px solid ${C.line}` }}>
            <div style={{ fontSize: 14, color: C.hi, fontWeight: "bold", letterSpacing: 1 }}>
              La chiave magica: <span style={{ color: C.ok, fontFamily: "monospace" }}>ftok()</span>
            </div>
          </div>
          <div style={{ padding: "16px 20px", display: "flex", flexDirection: "column", gap: 12 }}>
            <div style={{ fontSize: 13, color: C.txt, lineHeight: 1.6 }}>
              In System V, processi slegati non possono passarsi un puntatore per condividere una memoria. 
              Devono "incontrarsi" chiedendo al Sistema Operativo la stessa risorsa tramite una <strong>Chiave Univoca</strong> (<code>key_t</code>, un intero a 32 bit).
            </div>
            <pre style={{ margin: 0, padding: "12px", background: C.panel, borderRadius: 6, border: `1px solid ${C.line}`, color: C.shm, fontSize: 13, fontFamily: "monospace" }}>
              key_t key = ftok(const char *pathname, int proj_id);
            </pre>
            <div style={{ fontSize: 13, color: C.txt, lineHeight: 1.6 }}>
              Come fa <code>ftok</code> a garantire che processi diversi generino lo stesso numero? Unisce 3 informazioni fisiche:
              <ul style={{ margin: "8px 0 0 20px", padding: 0, color: C.mut, lineHeight: 1.8 }}>
                <li>L'<strong>Inode</strong> del file indicato da <code>pathname</code> (deve essere un file reale ed esistente).</li>
                <li>Il <strong>Device Number</strong> (il disco/partizione) dove si trova il file.</li>
                <li>Gli <strong>8 bit meno significativi</strong> del parametro <code>proj_id</code> (un intero a tua scelta).</li>
              </ul>
              Se due processi (es. il <em>Responsabile</em> e l'<em>Utente</em>) chiamano <code>ftok</code> passando lo stesso identico percorso del file e lo stesso intero (es. <code>100</code>), <strong>il kernel restituirà loro la stessa chiave</strong>. Usando quella chiave su <code>msgget</code> o <code>shmget</code>, il kernel saprà che stanno cercando di collegarsi alla stessa identica risorsa.
            </div>
          </div>
        </div>
        {/* ---------------------------------------------------- */}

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

        {/* tabella comparativa a 6 colonne */}
        <div style={{ maxWidth: 940, margin: "0 auto 40px" }}>
          <div style={{ fontSize: 11, color: C.dim, letterSpacing: 2, marginBottom: 12, fontWeight: "bold" }}>
            CONFRONTO TRA I MECCANISMI
          </div>
          <div style={{ border: `1px solid ${C.line}`, borderRadius: 8, overflow: "hidden" }}>
            <div style={{ display: "grid", gridTemplateColumns: "1fr 1.2fr 1.2fr 1.2fr 1fr 1.2fr", background: C.panel, borderBottom: `1px solid ${C.line}` }}>
              {["PROPRIETÀ", "SHARED MEM", "SEMAFORI", "MSG QUEUE", "PIPE/FIFO", "SEGNALI"].map((h, i) => (
                <div key={h} style={{
                  padding: "12px 10px", fontSize: 10, letterSpacing: 1, fontWeight: "bold", textAlign: "center",
                  color: i === 0 ? C.mut : [C.shm, C.sem, C.mq, C.pipe, C.sig][i - 1],
                  borderRight: i < 5 ? `1px solid ${C.line}` : "none",
                }}>{h}</div>
              ))}
            </div>
            {COMPARISON.map((row, i) => (
              <div key={i} style={{
                display: "grid", gridTemplateColumns: "1fr 1.2fr 1.2fr 1.2fr 1fr 1.2fr",
                background: i % 2 === 0 ? C.card : C.panel,
                borderBottom: i < COMPARISON.length - 1 ? `1px solid ${C.line}` : "none",
              }}>
                <div style={{ padding: "10px 10px", fontSize: 10, color: C.txt, borderRight: `1px solid ${C.line}`, fontWeight: "bold" }}>{row.prop}</div>
                <div style={{ padding: "10px 10px", fontSize: 10, color: C.shm + "ee", fontFamily: "monospace", borderRight: `1px solid ${C.line}`, textAlign: "center" }}>{row.shm}</div>
                <div style={{ padding: "10px 10px", fontSize: 10, color: C.sem + "ee", fontFamily: "monospace", borderRight: `1px solid ${C.line}`, textAlign: "center" }}>{row.sem}</div>
                <div style={{ padding: "10px 10px", fontSize: 10, color: C.mq + "ee", fontFamily: "monospace", borderRight: `1px solid ${C.line}`, textAlign: "center" }}>{row.mq}</div>
                <div style={{ padding: "10px 10px", fontSize: 10, color: C.pipe + "ee", fontFamily: "monospace", borderRight: `1px solid ${C.line}`, textAlign: "center" }}>{row.pipe}</div>
                <div style={{ padding: "10px 10px", fontSize: 10, color: C.sig + "ee", fontFamily: "monospace", textAlign: "center" }}>{row.sig}</div>
              </div>
            ))}
          </div>
        </div>
      </div>
    </div>
  );
}