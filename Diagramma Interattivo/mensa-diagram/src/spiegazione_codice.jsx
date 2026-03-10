import { useState } from "react";

// Palette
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

const SOURCES = [
  {
    id: "responsabile",
    file: "responsabile_mensa.c",
    tag: "MASTER",
    color: C.ok,
    desc: "Processo padre. Crea tutte le risorse IPC, lancia i figli, gestisce l'orologio simulato e il loop principale della simulazione.",
    steps: [
      {
        title: "Bootstrap e signal handler",
        fn: "main() — prima parte",
        body: `Il primo passo è registrare atexit(libera_risorse_ipc): qualunque cosa succeda — crash, SIGINT, exit normale — le risorse IPC vengono distrutte.

Signal handler configurati con sigaction():
  SIGINT / SIGTERM / SIGQUIT / SIGHUP → exit(EXIT_FAILURE) → scatta atexit
  SIGTSTP bloccato — impedisce Ctrl+Z che sospende il processo
  SIGPIPE ignorato — evita crash su pipe rotte

srand(time(NULL) ^ getpid()) — lo XOR con getpid garantisce semi diversi anche se due processi partono nello stesso secondo.`,
        ipc: [],
      },
      {
        title: "Lettura configurazione e menu",
        fn: "recupero_dati() → controllo_parametri() → leggi_menu()",
        body: `recupero_dati() apre il .conf e per ogni riga fa:
  strtok(line, ": \\t\\n\\v\\r") → 3 token: parametro, valore, commento
  strtod() per tutti i valori (supporta notazione scientifica, es. 1e6 per n_nano_secs)
  Verifica finale: parameter_count deve essere esattamente 26.

controllo_parametri() valida i range. Casi speciali:
  MIN_WORKERS = NUM_STAZIONI_DISTRIBUZIONE = 4 (almeno 1 operatore per stazione)
  MAX_USERS_PER_GROUP == 0 → gruppi disabilitati, si salta il check correlato

leggi_menu() legge sezioni in ordine obbligatorio: PRIMI → SECONDI → DOLCI → CAFFÈ.
  Dolci e caffè vanno tutti sulla stazione TS_CAFFE con QT_INFINITA_PIATTI = -99.`,
        ipc: [],
      },
      {
        title: "Creazione risorse IPC",
        fn: "inizializza_risorse_ipc()",
        body: `Solo il responsabile usa _create (IPC_CREAT | IPC_EXCL). Tutti gli altri useranno _get.

Shared memory (4 segmenti): shmem_create() internamente:
  ftok(path, key_id) → shmget(IPC_CREAT|IPC_EXCL|0660) → sem_create(mutex, key_id+100) → shmat() → memset(0)

Semafori: sem_seats e sem_srvc creati con n_sem = numero postazioni per stazione.
  Gruppi: MAX_GROUPS = MAX_USERS / MIN_X_USERS_PER_GROUP → fino a 125 semafori per set.

Code messaggi (12 code): mqueue_create() → msgget(key, IPC_CREAT|IPC_EXCL|0660).`,
        ipc: [
          { k: "SHM", c: C.shm, l: "shmem_create() × 4 — crea e aggancia i 4 segmenti" },
          { k: "SEM", c: C.sem, l: "sem_create() × N set — tutti i semafori della simulazione" },
          { k: "MQ",  c: C.mq,  l: "mqueue_create() × 12 — tutte le code messaggi" },
        ],
      },
      {
        title: "Fork dei processi figli",
        fn: "crea_sub_processo() × (NOF_WORKERS + NOF_USERS + 2)",
        body: `Ogni figlio viene creato con fork() + execve(). Argomenti passati via argv:
  Operatore:  [ftok_path]
  Utente:     [ftok_path, flag_ticket, id_gruppo]
  Terminale:  [ftok_path, label (TIMBRATRICE|TAVOLI)]

Process group: tutti i figli entrano nello stesso pgid_figli.
  setpgid() chiamata SIA dal padre che dal figlio (evita race condition).
  Il primo figlio diventa group leader con setpgid(0,0).
  kill(-pgid_figli, SIGTERM) termina tutti in un colpo.
  _exit() se execve fallisce — evita di eseguire atexit del padre nel figlio.

Ordine fork + attesa init:
  1. Fork NOF_WORKERS operatori → attendi_azione_processi(ctrl_operatori, N)
  2. Fork NOF_USERS utenti (con gruppi se configurati) → attendi_azione_processi(ctrl_utenti, N)
  3. Fork 2 terminali → attendi_azione_processi(ctrl_terminali, 2)`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_set_value(ctrl, N) poi sem_wait_zero(timeout=5s) per ogni gruppo di figli" },
        ],
      },
      {
        title: "Distribuzione stazioni e assegnazione OSP",
        fn: "inizializza_array_assegnazioni() + assegna_operatori()",
        body: `Distribuzione proporzionale — le stazioni più lente ricevono più operatori:
  1. Quota base: floor(NOF_WORKERS × AVG_SRVC_s / Σ AVG_SRVC) per ogni stazione
  2. Operatori rimanenti: vanno alle stazioni con parte frazionaria più alta (metodo Hamilton)
  3. Fisher-Yates shuffle dell'array risultante

Assegnazione via protocollo OSP (sincrono, uno per uno):
  Per ogni operatore nell'array shufflato:
    send OSPRequest{type=OSP_TYP_ASSIGN_OPR, client=getpid(), payload=TipoStazione}
    receive OSPResponse{type=getpid()} — aspetta la conferma prima di procedere al prossimo`,
        ipc: [
          { k: "MQ", c: C.mq, l: "mqueue_send + mqueue_receive(mq_assign, getpid()) × NOF_WORKERS" },
        ],
      },
      {
        title: "Loop principale — orologio simulato",
        fn: "simulazione_mensa()",
        body: `Ogni iterazione = 1 minuto simulato = sleep(n_nano_secs ns).
Il clock parte da 0 e viene teleportato a 11:30 al primo tick del giorno.

Eventi puntuali (compare_clock_time == 0):
  11:30 → START_DAY: resetta IPC giornalieri, sveglia tutti, assegna operatori, primo refill
  12:00 → OPEN: scrive stato, sveglia tutti
  14:00 → CLOSE: sveglia tutti, operazioni_chiusura_mensa(), check overload
  14:30 → END_DAY: sveglia tutti, stampa statistiche giornaliere

Evento periodico: refill ogni 10 minuti tra le 12:10 e le 13:50.
Ogni tick (non bloccante): gestione_comunicazioni_in_entrata() → broker MCP con NOWAIT.
Trick cambio giorno: set_clock_time(23,59) + step_clock_time() → overflow → clock.day++`,
        ipc: [
          { k: "SHM", c: C.shm, l: "shmem_write(&stato) ad ogni cambio stato" },
          { k: "SEM", c: C.sem, l: "sem_set_value(sim_status[IDX], N) per svegliare i figli" },
          { k: "MQ",  c: C.mq,  l: "mqueue_receive_nowait(mq_comm_resp, -COMM_DISRD) ogni tick" },
        ],
      },
      {
        title: "Broker MCP — comunicazioni in entrata",
        fn: "gestione_comunicazioni_in_entrata()",
        body: `Chiamata ogni tick con NOWAIT — non blocca l'orologio.
Riceve con tipo -MCP_TYP_COMM_DISRD → priorità:
  PROC_INT (0xFD) > NEW_USRS (0xFE) > COMM_DISRD (0xFF)

COMM_DISRD: inietta SIPRequest{COMM_DISRD, payload=STOP_DURATION} in mq_srvc[TS_CASSA]
  per ogni postazione cassa. L'operatore dorme payload × n_nano_secs / 60 ns.

NEW_USRS: fork nuovi utenti → attendi init → segnala loro END_DAY → risponde SUCCESS.
  add_new_users.c aspetta questo SUCCESS prima di terminare.`,
        ipc: [
          { k: "MQ", c: C.mq, l: "mqueue_receive_nowait(mq_comm_resp, -COMM_DISRD)" },
          { k: "MQ", c: C.mq, l: "mqueue_send(mq_srvc[CASSA], COMM_DISRD) per ogni postazione" },
          { k: "MQ", c: C.mq, l: "mqueue_send(mq_comm_resp, PID_richiedente, response)" },
        ],
      },
      {
        title: "Chiusura della giornata",
        fn: "operazioni_chiusura_mensa()",
        body: `Drenaggio ordinato di tutte le code SIP alle 14:00:
1. SIP_INT_SRVC a timbratrice e tavoli
2. Broadcast SIP_INT_SRVC a tutti gli operatori di ogni stazione
3. Loop NOWAIT su ogni mq_srvc[s]: per ogni SIP_PROC_WAIT trovato →
   risponde con SIP_CODE_STOP_WAIT (PID utente come type)
4. Broadcast WNP_INT_WAIT agli operatori in attesa posto
5. Conta utenti rimasti in coda → se > OVERLOAD_THRESHOLD → fine simulazione`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_send / broadcast a tutte le code SIP e WNP" },
          { k: "SEM", c: C.sem, l: "sem_get_value(count_wt_operatori[s]) per sapere quanti notificare" },
        ],
      },
    ],
  },
  {
    id: "operatore",
    file: "operatore.c",
    tag: "WORKER",
    color: "#60a5fa",
    desc: "Processo worker. Aspetta l'assegnazione di una stazione, occupa una postazione, serve gli utenti in coda e va in pausa periodicamente.",
    steps: [
      {
        title: "Init e attesa stati",
        fn: "main() + load_ipc_resources()",
        body: `load_ipc_resources() usa _get (non _create) — aggancia risorse già esistenti.
Dopo l'init: sem_lock(ctrl_operatori, 0) → decrementa il countdown latch del responsabile.

Loop principale macchina a stati:
  do {
    sem_lock(sim_status, IDX_SEGNALA_OPERATORI)   ← bloccante
    shmem_read(&stato)
  } while(stato == stato_precedente)              ← evita falsi risvegli

  switch(stato):
    START_DAY → esegui_task_inizio_lavoro()
    OPEN      → esegui_task_apertura_mensa()
    END_DAY   → esegui_task_fine_lavoro()
    CLOSE     → niente (gestisce il responsabile)`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_lock(ctrl_operatori) — segnala init" },
          { k: "SEM", c: C.sem, l: "sem_lock(sim_status, IDX_OPERATORI) — attende cambio stato" },
          { k: "SHM", c: C.shm, l: "shmem_read(&stato, &shmem_sim_status)" },
        ],
      },
      {
        title: "Ricezione stazione e occupazione posto",
        fn: "esegui_task_inizio_lavoro()",
        body: `Protocollo OSP per ricevere la stazione assegnata:
  mqueue_receive(mq_assign, OSP_TYP_ASSIGN_OPR, ...) — tipo positivo = match esatto
  Risponde con OSPResponse{type = request.client = PID_responsabile}
  Pattern richiesta/risposta su coda singola: il type della risposta è il PID del destinatario.

Occupazione postazione con cerca_posto_lavoro():
  sem_lock_nowait su ogni sem del set sem_seats[staz_assegn]:
    SEM_SUCCESS (1→0) → posto occupato, posto_assegn = i
    SEM_ZERO_VAL_ERR  → già occupato, prova il prossimo
  Se tutti occupati → posto_assegn = -1 → dovrà aspettare con WNP`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_assign, OSP_TYP_ASSIGN_OPR)" },
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_assign, PID_responsabile, response)" },
          { k: "SEM", c: C.sem, l: "sem_lock_nowait(sem_seats[staz], i) × posti" },
        ],
      },
      {
        title: "Attesa posto libero (se necessario)",
        fn: "attendi_turno_di_lavoro()",
        body: `Usato solo se posto_assegn == -1.

1. sem_release(count_wt_operatori, staz) — "sono in coda per un posto"
2. mqueue_receive(mq_seats[staz], -WNP_TYP_AVAIL) — tipo negativo = priorità:
   WNP_INT_WAIT (0xF7) prima di WNP_AVAIL (0xF8) → chiusura gestita per prima
3. sem_lock(count_wt_operatori, staz) — "non sono più in coda"
4. Se INT_WAIT → return RET_INTERR
5. Se AVAIL → sem_lock(sem_seats[message.payload]) → posto_assegn = payload`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_release(count_wt_operatori, staz)" },
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_seats[staz], -WNP_AVAIL)" },
          { k: "SEM", c: C.sem, l: "sem_lock(sem_seats[payload]) — occupa il posto notificato" },
        ],
      },
      {
        title: "Servizio utenti",
        fn: "process_request()",
        body: `Attende sulla coda della stazione con priorità:
  mqueue_receive(mq_srvc[staz], -SIP_PROC_WAIT)
  Ordine: INT_SRVC(0xF9) > COMM_DISRD(0xFA) > PROC_RETR(0xFB) > PROC_WAIT(0xFC)

INT_SRVC   → return RET_INTERR
COMM_DISRD → sleep(payload × n_nano_secs / 60) → return RET_SUCCESS

Stazioni food (PROC_WAIT / PROC_RETR):
  Legge quant[payload] con shmem_read_lock.
  Disponibile: decrementa, risponde AVAILABLE{i_sem=posto_assegn},
    sleep(tempo_servizio), sem_release(sem_srvc[posto]).
  Esaurito: risponde FINISHED{i_sem}, poi sem_lock(sem_srvc[posto])
    → si blocca aspettando PROC_RETR dall'utente.

Cassa: payload è bitmask octal FIRST(01)|SECOND(02)|COFFEE(04)|DISCOUNT(010).
  Calcola prezzo e applica sconto se bit DISCOUNT settato.`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_srvc[staz], -SIP_PROC_WAIT)" },
          { k: "SHM", c: C.shm, l: "shmem_read_lock(stazioni) → decrementa quant → write_release" },
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_srvc[staz], PID_utente, response)" },
          { k: "SEM", c: C.sem, l: "sem_release(sem_srvc[staz], posto_assegn) — sblocca utente" },
        ],
      },
      {
        title: "Decisione pausa",
        fn: "decisione_pausa()",
        body: `Guard in sequenza (tutte devono passare):
  1. GENERA_PROBABILITA(50%)
  2. count_pause < nof_pause — limite giornaliero
  3. Copertura disponibile:
     sem_lock_nowait(count_wt_operatori) → SEM_SUCCESS = c'è qualcuno in attesa → ok
     SEM_ZERO_VAL_ERR = nessuno in attesa: conta operatori attivi con sem_lock_nowait su sem_seats[i].
     Se operatori_attivi <= 1 → sono solo io → non posso.

Se passa:
  mqueue_send(mq_seats, WNP_AVAIL, {payload=posto_assegn})
  sem_release(sem_seats[posto_assegn]) — libera postazione (0→1)
  posto_assegn = -1, count_pause++
  sleep(15min ±30% × n_nano_secs)`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_lock_nowait(count_wt_opr) e sem_lock_nowait(sem_seats[i])" },
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_seats, WNP_AVAIL, {posto_assegn})" },
          { k: "SEM", c: C.sem, l: "sem_release(sem_seats[posto_assegn])" },
        ],
      },
      {
        title: "Fine giornata e reset",
        fn: "esegui_task_fine_lavoro()",
        body: `Se posto_assegn != -1 (non era in pausa):
  aggiorna_statistiche(STAT_NUM_PIATTI_AVANZATI): doppio read_lock su shmem_stat e shmem_stazioni.
  Guard: if(num_primi_avanzati_day > 0) break → evita doppio conteggio tra operatori della stessa stazione.
  sem_release(sem_seats[posto_assegn]) — libera la postazione.

Reset per il giorno successivo: attivo = 0, count_pause = 0.
Il processo NON termina — riprende il loop dei stati aspettando START_DAY.`,
        ipc: [
          { k: "SHM", c: C.shm, l: "read_lock(stat) + read_lock(stazioni) → aggiorna → write_release ×2" },
          { k: "SEM", c: C.sem, l: "sem_release(sem_seats[posto_assegn])" },
        ],
      },
    ],
  },
  {
    id: "utente",
    file: "utente.c",
    tag: "USER",
    color: C.mq,
    desc: "Processo utente. Timbra il ticket, visita le stazioni nell'ordine ottimale, paga alla cassa e trova posto a tavola.",
    steps: [
      {
        title: "Init e identità",
        fn: "main() + load_ipc_resources()",
        body: `3 argomenti: ftok_path, flag_ticket (0/1), id_gruppo.
Codifica id_gruppo:
  < 0 → leader del gruppo abs(id) — IS_GROUP_LEADER(gid) = gid < 0
  > 0 → membro del gruppo id
  = 0 → singolo (NO_GROUP)
GET_GROUP_SEM_IDX(x) = abs(x) - 1 → indice nel set di semafori dei gruppi.

Il leader legge e salva il valore di sem_count_groups in num_utenti_gruppo_init.
Serve perché count_groups viene decrementato dai membri che abbandonano il gruppo.
A fine giornata solo il leader lo ripristina.

shmem_stazioni caricata in sola lettura (shmem_get_ro → shmat con SHM_RDONLY).
atexit(free_all_resources) libera solo gli ArrayList — l'utente non possiede risorse IPC.`,
        ipc: [
          { k: "SHM", c: C.shm, l: "shmem_get_ro(stazioni, par_aux, sim_status) — sola lettura" },
          { k: "SEM", c: C.sem, l: "sem_lock(ctrl_utenti, 0) — segnala init" },
        ],
      },
      {
        title: "Attesa apertura",
        fn: "main() — macchina a stati",
        body: `Loop do-while su sem_sim_status[IDX_UTENTI].
Il responsabile imposta quel semaforo a NOF_USERS × 2 per ogni cambio stato:
  il ×2 copre OPEN e END_DAY (due risvegli per giornata per processo).

Risponde solo a:
  OPEN     → reset_arraylist() poi esegui_task_utente()
  END_DAY  → solo il leader ripristina i semafori del gruppo

START_DAY e CLOSE vengono consumati senza azione.`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_lock(sim_status, IDX_SEGNALA_UTENTI)" },
          { k: "SHM", c: C.shm, l: "shmem_read(&stato)" },
        ],
      },
      {
        title: "Timbratrice (se ha il ticket)",
        fn: "validazione_biglietto()",
        body: `Solo se flag_ticket == 1. Il pattern sicuro per le code bloccanti:
  1. mqueue_send(mq_ticket, PROC_WAIT, {client=getpid(), time_enqueue=time_ns()})
  2. controlla_stato_simulazione() — legge la shmem: se stato != OPEN → return RET_INTERR
     (finestra di sicurezza: evita di bloccarsi quando la mensa sta chiudendo)
  3. mqueue_receive(mq_ticket, getpid(), response) — attesa bloccante
  4. elapsed = response.time_served - request.time_enqueue → aggiorna statistiche
  5. Se STOP_WAIT → mensa chiusa → return RET_INTERR
  6. Se AVAILABLE → sem_lock(sem_ticket_utenti, 0) → aspetta la timbratura fisica

Il terminale risponde AVAILABLE PRIMA di dormire → time_served misura il tempo di attesa in coda.`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_ticket, PROC_WAIT, request)" },
          { k: "SHM", c: C.shm, l: "controlla_stato_simulazione() — check pre-blocco" },
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_ticket, getpid(), response)" },
          { k: "SEM", c: C.sem, l: "sem_lock(sem_ticket_utenti, 0) — aspetta timbratura" },
        ],
      },
      {
        title: "Scelta del menu",
        fn: "scegli_piatti(menu_scelto, TS_NESSUNA)",
        body: `Lavora sull'array locale stazioni[] già caricato in RO all'init — nessuna IPC.

Prima chiamata (filtro == TS_NESSUNA):
  menu_scelto[PRIMI] = menu_scelto[SECONDI] = CODICE_PIATTO_SCELTO (0)
  GENERA_PROBABILITA(70%) → menu_scelto[CAFFE] = 0 o CODICE_PIATTO_NON_SCELTO (-1)
  Popola available_dishes[s] con tutti gli indici 0..num_piatti-1
  arraylist_random_choice → scelta casuale → arraylist_remove (no duplicati)

Codici in menu_scelto[]:
  0   = CODICE_PIATTO_SCELTO    → vuole la categoria, piatto da scegliere
  -1  = CODICE_PIATTO_NON_SCELTO → non vuole (solo caffè all'inizio)
  -2  = CODICE_CATEGORIA_FINITA  → voleva ma tutti i piatti erano esauriti
  ≥0  = indice del piatto scelto (sovrascrive il valore 0 iniziale)`,
        ipc: [],
      },
      {
        title: "Scelta stazione ottimale",
        fn: "scegli_stazione_meno_affollata()",
        body: `Per ogni stazione ancora in staz_rimaste (ArrayList: PRIMI, SECONDI, CAFFÈ):
  mqueue_msg_count(mq_srvc[s]) → msgctl(IPC_STAT) → legge msg_qnum (messaggi in coda)
Sceglie quella con msg_qnum minore, poi la rimuove da staz_rimaste.

La CASSA non è mai in staz_rimaste — è sempre visitata per ultima.
La scelta viene ripetuta prima di ogni stazione → la decisione è dinamica, non fissa.`,
        ipc: [
          { k: "MQ", c: C.mq, l: "mqueue_msg_count(mq_srvc[s]) × staz_rimaste.length" },
        ],
      },
      {
        title: "Coda e servizio alla stazione",
        fn: "effettua_ordinazione()",
        body: `Prima visita → type = SIP_TYP_PROC_WAIT
Retry (dopo piatto esaurito) → type = SIP_TYP_PROC_RETR (priorità più alta in coda)
  Su retry: PRIMA invia PROC_RETR, POI sem_release(sem_srvc, retry_idx) — ordine critico.

Payload: stazioni food = indice del piatto; cassa = bitmask FIRST(01)|SECOND(02)|COFFEE(04)|DISCOUNT(010).

Risposta AVAILABLE → sem_lock(sem_srvc[staz], response.i_sem) — attende fine servizio.

Risposta FINISHED → l'operatore è bloccato in attesa:
  scegli_piatti(menu, stazione) — scegli altro da available_dishes[s]
  Se available_dishes è vuoto → CATEGORIA_FINITA:
    Se PRIMI e SECONDI entrambi finiti → RET_GIVE_UP (esce dalla mensa)
    Altrimenti → RET_SKIP_CATEGORY (salta la stazione)
  Se c'è un altro piatto → RET_RETRY_CATEGORY → ritorna in coda con PROC_RETR

Risposta STOP_WAIT → mensa chiusa → RET_INTERR.`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_srvc[staz], PROC_WAIT|PROC_RETR, request)" },
          { k: "SEM", c: C.sem, l: "sem_release(sem_srvc[staz], retry_idx) — sblocca opr su retry" },
          { k: "SHM", c: C.shm, l: "controlla_stato_simulazione() — check pre-blocco" },
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_srvc[staz], getpid(), response)" },
          { k: "SEM", c: C.sem, l: "sem_lock(sem_srvc[staz], response.i_sem) — attende servizio" },
        ],
      },
      {
        title: "Barriera di gruppo",
        fn: "gestione_membri_gruppo(GRP_PRENOTA)",
        body: `Tre semafori per gruppo: mutex (init=1), count (init=N membri), wait (init=0).

GRP_PRENOTA — prima di trovare posto a tavola:
  sem_lock(mutex_groups, idx) — sezione critica
  Se wait_groups == 0 → PRIMO arrivato:
    Legge count_groups → N membri ancora attivi
    sem_set_value(wait_groups, N) — alza la barriera
    Invia richiesta tavoli per N posti (solo il primo prenota per tutti)
  sem_lock(wait_groups, idx) — "sono arrivato" (decrementa)
  sem_release(mutex_groups, idx)
  sem_wait_zero(wait_groups, idx, -1) — aspetta che tutti arrivino (barriera → 0)

GRP_LASCIA — abbandono del gruppo:
  sem_lock(count_groups) — decrementa membri
  sem_lock_nowait(wait_groups) — se barriera già attiva, la decrementa

Reset fine giornata (solo leader):
  sem_set_value(count_groups, N_originale)
  sem_set_value(wait_groups, 0)`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_lock(mutex_groups, idx)" },
          { k: "SEM", c: C.sem, l: "sem_lock(wait_groups, idx) — decrementa barriera" },
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_tavoli, PROC_WAIT, {payload=N}) — solo primo" },
          { k: "SEM", c: C.sem, l: "sem_wait_zero(wait_groups, idx, -1)" },
        ],
      },
      {
        title: "Consumazione e uscita",
        fn: "trova_posto_tavolo() — consumazione + statistiche",
        body: `Tempo di consumazione additivo in minuti simulati:
  primo   → genera_valore_intervallo_percent(10, 30%)
  secondo → genera_valore_intervallo_percent(15, 30%)
  caffè   → genera_valore_intervallo_percent(5,  30%)
sleep_ns(min_consumazione × n_nano_secs) — n_nano_secs è durata di 1 minuto in ns.
Nota: non si divide per 60 perché min_consumazione è già in minuti.

Dopo mangiato: sem_release(sem_tavoli, 0) — incrementa contatore posti liberi.
Il terminale tavoli era bloccato su sem_lock(sem_tavoli, 0) per il prossimo in coda.

Tre esiti statistici:
  SERVITO     → ha pagato alla cassa → num_utenti_serviti++
  NON SERVITO → RET_GIVE_UP (PRIMI e SECONDI tutti esauriti) → num_utenti_non_serviti++
  RINUNCIA    → STOP_WAIT dai tavoli dopo aver pagato → num_utenti_rinuncia++`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_release(sem_tavoli, 0) — libera il posto" },
          { k: "SHM", c: C.shm, l: "shmem_read_lock + write_release → statistiche" },
        ],
      },
    ],
  },
  {
    id: "terminale",
    file: "terminale.c",
    tag: "TERMINAL",
    color: C.sem,
    desc: "Stessa istanza binaria, due comportamenti: gestisce la timbratrice oppure i tavoli in base alla label passata come argomento.",
    steps: [
      {
        title: "Polimorfismo via label",
        fn: "main() + load_ipc_resources()",
        body: `Il responsabile lancia il binario due volte con argv[2] diverso:
  "TIMBRATRICE" → si aggancia a mq_ticket_utenti e sem_ticket_utenti
  "TAVOLI"      → si aggancia a mq_tavoli e sem_tavoli

Le variabili id_sem_risorsa e id_mqueue_risorsa sono le stesse — puntano a risorse diverse.
Non ha atexit. Non carica shmem_stazioni.

Macchina a stati identica agli altri, risponde solo a OPEN.
Due condizioni di uscita da esegui_task_terminale():
  1. shmem_read(&stato): if(stato != OPEN) break — all'inizio di ogni iterazione
  2. request.type == SIP_TYP_INT_SRVC dopo la mqueue_receive`,
        ipc: [
          { k: "SEM", c: C.sem, l: "sem_lock(ctrl_terminali) — segnala init" },
          { k: "SEM", c: C.sem, l: "sem_lock(sim_status, IDX_TERMINALI) — attende OPEN" },
        ],
      },
      {
        title: "Servizio timbratrice",
        fn: "esegui_task_terminale() — label = TIMBRATRICE",
        body: `Per ogni utente in coda:
1. mqueue_receive(mq_ticket, -SIP_PROC_WAIT) — attende
2. Invia SIPResponse{AVAILABLE, time_served=time_ns()} SUBITO
   L'utente si sblocca dalla receive e va su sem_lock(sem_ticket_utenti)
3. sleep_ns(avg_srvc_ticket × n_nano_secs / 60) — simula la timbratura
4. sem_release(sem_ticket_utenti, 0) — sblocca l'utente

Perché risponde prima di dormire: time_served viene settato PRIMA del sleep.
L'utente calcola elapsed = time_served - time_enqueue = tempo di ATTESA IN CODA (non di servizio).`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_ticket, -SIP_PROC_WAIT)" },
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_ticket, PID_utente, response)" },
          { k: "SEM", c: C.sem, l: "sem_release(sem_ticket_utenti, 0)" },
        ],
      },
      {
        title: "Servizio tavoli",
        fn: "esegui_task_terminale() — label = TAVOLI",
        body: `Ordine INVERTITO rispetto alla timbratrice: prima accumula i posti, poi risponde.

1. mqueue_receive(mq_tavoli, -SIP_PROC_WAIT) — request.payload = N posti richiesti
2. for(k = 0; k < request.payload; k++): sem_lock(sem_tavoli, 0)
   Accumula N posti che si liberano man mano (utenti che finiscono di mangiare).
   sem_tavoli è un contatore: parte da NOF_TABLES_SEATS, decrementato qui, incrementato dagli utenti.
3. Solo DOPO: mqueue_send(mq_tavoli, PID_utente, {AVAILABLE})
   NON fa sem_release — i posti sono stati "consumati" dai sem_lock.

Il sem_release su sem_tavoli lo fa l'UTENTE dopo aver mangiato — non il terminale.`,
        ipc: [
          { k: "MQ",  c: C.mq,  l: "mqueue_receive(mq_tavoli, -SIP_PROC_WAIT)" },
          { k: "SEM", c: C.sem, l: "sem_lock(sem_tavoli, 0) × request.payload" },
          { k: "MQ",  c: C.mq,  l: "mqueue_send(mq_tavoli, PID_utente, {AVAILABLE})" },
        ],
      },
    ],
  },
  {
    id: "esterni",
    file: "communication_disorder.c / add_new_users.c",
    tag: "EXTERNAL",
    color: C.err,
    desc: "Processi esterni lanciabili a simulazione avviata. Non appartengono al process group. Comunicano col responsabile via protocollo MCP.",
    steps: [
      {
        title: "Pattern MCP client",
        fn: "main() — identico nei due file",
        body: `Entrambi seguono lo stesso schema:
1. Legge argv[2]: STOP_DURATION (secondi reali, max 3600) o N_NEW_USERS (max 20)
2. sem_get(stdout) + mqueue_get(comm_resp) — solo 2 risorse necessarie
3. MCPRequest{type=MCP_TYP_*, client=getpid(), payload=valore}
4. mqueue_send(mq_comm_resp, request.type, ...)
5. mqueue_receive(mq_comm_resp, getpid(), response) — attesa bloccante
6. switch(response.status_code):
     SUCCESS  → stampa log di conferma
     REJECTED → stampa che non è possibile ora
     ERROR    → exit(EXIT_FAILURE)`,
        ipc: [
          { k: "MQ", c: C.mq, l: "mqueue_send(mq_comm_resp, MCP_TYP_*, request)" },
          { k: "MQ", c: C.mq, l: "mqueue_receive(mq_comm_resp, getpid(), response)" },
        ],
      },
      {
        title: "Differenze tra i due",
        fn: "payload e logica lato responsabile",
        body: `COMMUNICATION DISORDER:
  payload = STOP_DURATION in secondi reali.
  Il responsabile inietta SIPRequest{COMM_DISRD, payload} in mq_srvc[TS_CASSA] per ogni postazione.
  L'operatore converte: payload × n_nano_secs / 60 (la conversione avviene nell'operatore, non nel responsabile).
  REJECTED se stato != OPEN.

ADD NEW USERS:
  payload = N nuovi utenti da creare.
  Il responsabile fa: fork → attendi init → segnala END_DAY ai nuovi → risponde SUCCESS.
  add_new_users.c aspetta questo SUCCESS prima di terminare — handshake sincrona.
  REJECTED se stato è CLOSE, END_DAY o END_SIM.`,
        ipc: [],
      },
    ],
  },
];

// ─── componenti ────────────────────────────────────────────────────────────

function IPCBadge({ k, c, l }) {
  return (
    <div style={{ display: "flex", alignItems: "flex-start", gap: 8, marginBottom: 8 }}>
      <span style={{
        fontSize: 10, padding: "3px 8px", borderRadius: 4,
        background: c + "22", color: c, border: `1px solid ${c}55`,
        fontFamily: "monospace", letterSpacing: 1, fontWeight: "bold",
        whiteSpace: "nowrap", marginTop: 1, flexShrink: 0,
      }}>{k}</span>
      <span style={{ fontSize: 12, color: C.txt, lineHeight: 1.5, fontFamily: "monospace" }}>{l}</span>
    </div>
  );
}

function StepCard({ step, idx, total, color }) {
  const [open, setOpen] = useState(false);
  return (
    <div style={{ display: "flex", gap: 14, position: "relative" }}>
      {/* numero + linea verticale */}
      <div style={{ display: "flex", flexDirection: "column", alignItems: "center", flexShrink: 0, width: 32 }}>
        <button onClick={() => setOpen(o => !o)} style={{
          width: 32, height: 32, borderRadius: "50%", flexShrink: 0,
          background: open ? color + "22" : C.card,
          border: `2px solid ${open ? color : C.line}`,
          display: "flex", alignItems: "center", justifyContent: "center",
          fontSize: 12, color: open ? color : C.mut, fontWeight: "bold",
          cursor: "pointer", zIndex: 1, transition: "all 0.2s",
        }}>{idx + 1}</button>
        {idx < total - 1 && (
          <div style={{ width: 2, flex: 1, background: C.line, minHeight: 16 }} />
        )}
      </div>

      {/* card */}
      <div style={{
        flex: 1, marginBottom: idx < total - 1 ? 12 : 0,
        border: `1px solid ${open ? color + "44" : C.line}`,
        borderRadius: 8, overflow: "hidden", transition: "border-color 0.2s",
      }}>
        <button onClick={() => setOpen(o => !o)} style={{
          width: "100%", display: "flex", justifyContent: "space-between",
          alignItems: "center", padding: "12px 16px",
          background: open ? color + "0d" : "transparent",
          border: "none", cursor: "pointer", textAlign: "left",
          transition: "background 0.2s",
        }}>
          <div>
            <div style={{ fontSize: 14, color: open ? color : C.hi, fontWeight: "bold" }}>
              {step.title}
            </div>
            <div style={{ fontSize: 11, color: C.dim, fontFamily: "monospace", marginTop: 4, fontWeight: "bold" }}>
              {step.fn}
            </div>
          </div>
          <span style={{ color: C.mut, fontSize: 14, flexShrink: 0, marginLeft: 10 }}>
            {open ? "▲" : "▼"}
          </span>
        </button>

        {open && (
          <div style={{ borderTop: `1px solid ${C.line}`, background: C.panel }}>
            <pre style={{
              margin: 0, padding: "16px 20px",
              fontSize: 13, color: C.txt, lineHeight: 1.85,
              whiteSpace: "pre-wrap", fontFamily: "'Courier New', monospace",
            }}>{step.body}</pre>
            {step.ipc.length > 0 && (
              <div style={{
                padding: "12px 20px 16px",
                borderTop: `1px solid ${C.line}`,
              }}>
                <div style={{ fontSize: 11, letterSpacing: 2, color: C.dim, marginBottom: 12, fontWeight: "bold" }}>
                  CHIAMATE IPC
                </div>
                {step.ipc.map((b, i) => <IPCBadge key={i} {...b} />)}
              </div>
            )}
          </div>
        )}
      </div>
    </div>
  );
}

export default function SpiegazioneCodice() {
  const [activeIdx, setActiveIdx] = useState(null);
  const src = activeIdx !== null ? SOURCES[activeIdx] : null;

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
          SIMULAZIONE MENSA — IPC SYSTEM V
        </div>
        <div style={{ fontSize: 18, letterSpacing: 2, color: C.hi, fontWeight: "bold" }}>
          SPIEGAZIONE SORGENTI
        </div>
      </div>

      <div style={{ flex: 1 }}>
        {/* griglia selezione sorgente */}
        <div style={{
          maxWidth: 940, margin: "0 auto 28px",
          display: "grid", gridTemplateColumns: "repeat(3, 1fr)", gap: 14,
        }}>
          {SOURCES.map((s, i) => (
            <button key={s.id} onClick={() => setActiveIdx(activeIdx === i ? null : i)}
              style={{
                padding: "18px 20px", cursor: "pointer", textAlign: "left",
                background: activeIdx === i ? s.color + "18" : C.card,
                border: `2px solid ${activeIdx === i ? s.color : C.line}`,
                borderRadius: 10, transition: "all 0.2s",
                boxShadow: activeIdx === i ? `0 0 16px ${s.color}22` : "none",
              }}>
              <div style={{ display: "flex", alignItems: "center", gap: 10, marginBottom: 8 }}>
                <span style={{
                  fontSize: 10, padding: "3px 8px", borderRadius: 4,
                  background: s.color + "22", color: s.color,
                  border: `1px solid ${s.color}55`, letterSpacing: 1, fontWeight: "bold"
                }}>{s.tag}</span>
                <span style={{ fontSize: 12, color: C.mut, fontWeight: "bold" }}>{s.steps.length} step</span>
              </div>
              <div style={{
                fontSize: 14, color: activeIdx === i ? s.color : C.hi,
                fontWeight: "bold", marginBottom: 6, transition: "color 0.2s",
              }}>{s.file}</div>
              <div style={{ fontSize: 12, color: C.txt, lineHeight: 1.6 }}>{s.desc}</div>
            </button>
          ))}
        </div>

        {/* walkthrough */}
        {src && (
          <div style={{ maxWidth: 940, margin: "0 auto", paddingBottom: "30px" }}>
            <div style={{
              padding: "14px 20px", marginBottom: 20,
              background: src.color + "0d", border: `1px solid ${src.color}33`,
              borderRadius: 8, fontSize: 13, color: C.txt,
            }}>
              <span style={{ color: src.color, fontWeight: "bold" }}>{src.file}</span>
              <span style={{ marginLeft: 10, color: C.mut }}>— clicca su ogni step per espandere la spiegazione</span>
            </div>

            {src.steps.map((step, idx) => (
              <StepCard key={idx} step={step} idx={idx} total={src.steps.length} color={src.color} />
            ))}
          </div>
        )}

        {activeIdx === null && (
          <div style={{ textAlign: "center", color: C.dim, fontSize: 14, marginTop: 40, fontWeight: "bold" }}>
            seleziona un sorgente per vedere il walkthrough passo per passo
          </div>
        )}
      </div>
    </div>
  );
}