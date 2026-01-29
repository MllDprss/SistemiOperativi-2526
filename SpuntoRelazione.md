# Relazione Progetto: Simulatore Mensa "Oasi del Golfo"
## Sistemi Operativi A.A. 2025/26

---

## 1. Introduzione

Il progetto implementa un simulatore di mensa universitaria/aziendale utilizzando tecniche di programmazione concorrente in ambiente Unix/Linux. La simulazione coinvolge tre tipologie di processi principali: il responsabile mensa, gli operatori delle stazioni di servizio e gli utenti.

### 1.1 Obiettivi
- Simulare il funzionamento realistico di una mensa con gestione code, servizio ai tavoli e pagamenti
- Utilizzare meccanismi IPC (Inter-Process Communication) di Unix: memoria condivisa, semafori e code di messaggi
- Massimizzare la concorrenza tra processi evitando attesa attiva
- Raccogliere statistiche dettagliate sul funzionamento della mensa

---

## 2. Architettura del Sistema

### 2.1 Processi

#### 2.1.1 Responsabile Mensa
Processo principale che:
- Crea e inizializza tutte le risorse IPC
- Genera i processi operatore e utente
- Simula il passare del tempo (1 minuto simulato = N_NANO_SECS nanosecondi reali)
- Coordina apertura/chiusura giornaliera
- Gestisce il rifornimento periodico delle stazioni
- Raccoglie e stampa statistiche
- Controlla le condizioni di terminazione (timeout/overload)

#### 2.1.2 Operatori
Processi che gestiscono le 4 stazioni di servizio (PRIMI, SECONDI, DESSERT, CASSA):
- Competono per occupare una postazione alla propria stazione
- Servono gli utenti in coda con tempi variabili
- Possono effettuare pause (max NOF_PAUSE al giorno) senza lasciare la stazione non presidiata
- Aggiornano le statistiche dopo ogni servizio

#### 2.1.3 Utenti
Processi che simulano i clienti della mensa:
- Scelgono casualmente un menu completo (primo, secondo, eventualmente dessert)
- Si recano alle stazioni corrispondenti
- Gestiscono l'esaurimento scorte scegliendo alternative
- Pagano alla cassa
- Occupano un tavolo per consumare il pasto
- Abbandonano la mensa se non serviti entro la chiusura

### 2.2 Stazioni di Servizio

Il sistema prevede 4 tipologie di stazioni:

| Stazione | Tempo Servizio | Variazione | Caratteristiche |
|----------|---------------|------------|-----------------|
| PRIMI | AVG_SRVC_PRIMI | ±50% | Scorte limitate, rifornimento periodico |
| SECONDI | AVG_SRVC_SECONDI | ±50% | Scorte limitate, rifornimento periodico |
| DESSERT | AVG_SRVC_COFFEE | ±80% | Scorte illimitate |
| CASSA | AVG_SRVC_CASSA | ±20% | Calcola e registra pagamenti |

---

## 3. Risorse IPC

### 3.1 Memoria Condivisa

Il sistema utilizza 4 segmenti di memoria condivisa:

1. **shmem_stat**: Statistiche della simulazione
   - Utenti serviti/non serviti
   - Piatti distribuiti/avanzati per tipo
   - Tempi di attesa medi per stazione
   - Incassi giornalieri e totali
   - Numero operatori attivi e pause

2. **shmem_stazioni**: Array delle 4 stazioni
   - Configurazione di ogni stazione
   - Quantità disponibile di ogni piatto
   - Prezzi (per la cassa)

3. **shmem_sstatus**: Stato corrente della simulazione
   - SSTATUS_START_DAY: Inizio giornata
   - SSTATUS_OPEN: Mensa aperta
   - SSTATUS_END_DAY: Fine giornata
   - SSTATUS_END_SIM: Fine simulazione

4. **shmem_aux_par**: Parametri ausiliari
   - N_NANO_SECS
   - OVERLOAD_THRESHOLD
   - NOF_PAUSE
   - NOF_TABLE_SEATS

### 3.2 Semafori

Il sistema utilizza 11 set di semafori:

| Semaforo | Tipo | Scopo |
|----------|------|-------|
| sem_ctrl_operatori | Singolo | Sincronizzazione inizializzazione/terminazione operatori |
| sem_ctrl_utenti | Singolo | Sincronizzazione inizializzazione/terminazione utenti |
| sem_seats_operatori_X | Array | Controllo postazioni di lavoro per stazione X |
| sem_srvc_utenti_X | Array | Sincronizzazione servizio utente-operatore per stazione X |
| sem_table_seats | Array | Controllo posti a tavola |

### 3.3 Code di Messaggi

Il sistema utilizza 9 code di messaggi:

- 4 code per richieste utenti (una per stazione)
- 4 code per notifiche operatori (postazioni liberate)
- 1 coda per gestione tavoli

#### Protocollo di Comunicazione
1. L'utente invia un messaggio `UserRequest` alla coda della stazione
2. L'operatore preleva la richiesta, elabora il servizio
3. L'operatore risponde con un `OperatorResponse` indirizzato al PID dell'utente
4. L'utente riceve la risposta e procede

---

## 4. Scelte Progettuali

### 4.1 Gestione delle Chiavi IPC

Invece di passare gli ID delle risorse IPC tramite argv (soluzione rigida), abbiamo optato per un sistema più flessibile:
- Un unico path di file (`token.key`) passato a tutti i processi
- ID simbolici definiti in `utility.h` (es. ID_SHMEM_STAT, ID_SEM_CTRL_OPERATORI)
- Generazione chiavi con `ftok(path, id)`

**Vantaggi**:
- Facile aggiungere/rimuovere risorse IPC
- Codice più manutenibile
- Nessun limite sul numero di argomenti argv

### 4.2 API per Memoria Condivisa

Abbiamo sviluppato un'API custom per semplificare l'uso della memoria condivisa:

```c
typedef struct {
    int id;              // ID segmento
    void *segment;       // Puntatore al segmento
    size_t size;        // Dimensione
    int id_sem;         // Semaforo di protezione
} shmem_seg;
```

Ogni segmento ha un **semaforo binario interno** che garantisce mutua esclusione automatica:
- `shmem_write()`: lock → scrittura → unlock
- `shmem_read()`: lock → lettura → unlock

**Vantaggi**:
- Protezione automatica da race condition
- Codice più pulito e leggibile
- Riduzione errori di sincronizzazione

### 4.3 Gestione Timeout senza semtimedop()

Per garantire portabilità, abbiamo evitato `semtimedop()` (specifica GNU/Linux) implementando un timeout con `alarm()`:

```c
semerr_t sem_wait_zero(int id, int i, int timeout_s) {
    struct sigaction sa;
    sa.sa_handler = void_handler;
    sigaction(SIGALRM, &sa, &old_sa);
    
    alarm(timeout_s);
    int result = semop(id, &sops_attesa, 1);
    alarm(0);
    
    return (errno == EINTR) ? SEM_TIMEOUT_ERR : SEM_SUCCESS;
}
```

### 4.4 Assegnazione Operatori alle Stazioni

All'inizio di ogni giornata, gli operatori vengono assegnati in modo intelligente:

1. **Copertura minima**: Almeno 1 operatore per stazione
2. **Distribuzione proporzionale**: Operatori extra assegnati in base a `AVG_SRVC_*`
   - Più tempo medio di servizio → più operatori assegnati
   - Formula: `operatori_extra_stazione = operatori_residui × (AVG_SRVC_stazione / Σ AVG_SRVC_tutte)`

**Esempio con 12 operatori totali**:
- Copertura minima: 4 operatori (1 per stazione)
- Residui: 8 operatori
- Se AVG_SRVC_CASSA è il più alto, la cassa riceve più operatori extra

### 4.5 Gestione Piatti Terminati

Quando un piatto è esaurito, l'utente:
1. Riceve risposta `available = 0` dall'operatore
2. Sceglie un altro piatto dello stesso tipo (usando `ArrayList`)
3. Se esauriti tutti i piatti del tipo, rinuncia e viene conteggiato come "non servito"

### 4.6 Meccanismo di Pause Operatori

Le pause rispettano il vincolo "almeno 1 operatore attivo per stazione":
```c
int decisione_pausa(void) {
    // Conta operatori attivi con tentativo lock non bloccante
    for(int i = 0; i < num_postazioni; i++) {
        if(sem_lock_nowait(sem_seats, i) == SEM_ZERO_VAL_ERR)
            operatori_attivi++;
        else
            sem_release(sem_seats, i);
    }
    
    if(operatori_attivi <= 1)
        return 1; // Non può andare in pausa
    
    // ... va in pausa e notifica tramite coda messaggi
}
```

### 4.7 Rifornimento Stazioni

Le stazioni PRIMI e SECONDI vengono rifornite:
1. **All'inizio della giornata** (7:00): AVG_REFILL_* porzioni per piatto
2. **Ogni 10 minuti** (10:00-20:20): +AVG_REFILL_* porzioni fino a MAX_PORZIONI_*

La stazione DESSERT ha scorte illimitate (`quant = -1`).

### 4.8 Logging Colorato

Per facilitare il debugging, i log usano colori ANSI:
- GIALLO: Responsabile Mensa
- VERDE: Operatori  
- CYAN: Utenti
- ROSSO: Errori

Attivato con flag `-DLOG_COLOR` nel Makefile.

---

## 5. Gestione Terminazione

### 5.1 Terminazione per Timeout
Condizione: `clock.day > SIM_DURATION`

La simulazione termina naturalmente dopo aver completato tutti i giorni previsti.

### 5.2 Terminazione per Overload
Condizione: `utenti_in_coda > OVERLOAD_THRESHOLD` alla chiusura giornaliera (20:30)

Procedura:
1. Conta messaggi in tutte le code utenti
2. Se supera soglia, imposta `SSTATUS_END_SIM`
3. Invia SIGUSR1 a tutti i processi
4. Attende terminazione con `sem_wait_zero()`
5. Stampa statistiche finali

---

## 6. Statistiche

### 6.1 Statistiche Raccolte

**Per utenti**:
- Serviti/non serviti (totali, giornalieri, medi)
- Tempi di attesa (complessivi e per stazione)

**Per piatti**:
- Distribuiti per tipo (totali, giornalieri, medi)
- Avanzati per tipo (totali, giornalieri, medi)

**Per operatori**:
- Numero attivi giornalieri/totali
- Numero pause giornaliere/totali

**Economici**:
- Incasso giornaliero
- Incasso totale
- Incasso medio giornaliero

### 6.2 Output Statistiche

Le statistiche vengono:
1. Stampate su stdout alla fine di ogni giornata
2. Salvate su file `output/statistiche.txt` in formato testuale
3. Stampate in forma aggregata alla fine della simulazione

---

## 7. Compilazione ed Esecuzione

### 7.1 Makefile

```bash
make debug    # Compilazione con debug (-g, -fsanitize=address)
make release  # Compilazione ottimizzata (-O2)
make run      # Compila ed esegue con config_dati.conf
make clean    # Rimuove file oggetto e binari
make free     # Libera risorse IPC e termina processi
```

### 7.2 Esecuzione Manuale

```bash
./bin/responsabile_mensa   

# Esempio
./bin/responsabile_mensa input/token.key input/config_dati.conf input/menu.txt
```

### 7.3 Test Terminazione

```bash
# Test timeout (2 giorni)
./bin/responsabile_mensa input/token.key input/config_timeout.conf input/menu.txt

# Test overload (molti utenti, pochi operatori)
./bin/responsabile_mensa input/token.key input/config_overload.conf input/menu.txt
```

---

## 8. Struttura File

```
.
├── src/
│   ├── responsabile_mensa.c
│   ├── operatore.c
│   ├── utente.c
│   ├── utility.c
│   ├── array_list.c
│   ├── message_queue.c
│   ├── semaphores.c
│   └── shared_memory.c
├── include/
│   ├── utility.h
│   ├── stazione_distribuzione.h
│   ├── array_list.h
│   └── ipc/
│       ├── message_queue.h
│       ├── semaphores.h
│       └── shared_memory.h
├── input/
│   ├── config_dati.conf
│   ├── config_timeout.conf
│   ├── config_overload.conf
│   ├── menu.txt
│   └── token.key
├── output/
│   └── statistiche.txt
├── Makefile
└── README.md
```

---

## 9. Requisiti Soddisfatti

- ✅ Uso di memoria condivisa, semafori e code di messaggi
- ✅ Evitata attesa attiva (solo semafori e code bloccanti)
- ✅ Processi separati con `execve()`
- ✅ Compilazione con `make`
- ✅ Flag richiesti: `-Wall -Wvla -Wextra -Werror`
- ✅ Massimizzazione concorrenza
- ✅ Deallocazione risorse IPC alla terminazione
- ✅ Funzionamento su sistemi multiprocessore
- ✅ Configurazione runtime (nessuna ricompilazione necessaria)

---

## 10. Possibili Miglioramenti Futuri

1. **Output CSV**: Aggiungere esportazione statistiche in formato CSV
2. **Interfaccia grafica**: Visualizzazione real-time dello stato della mensa
3. **Statistiche avanzate**: Distribuzione tempi di attesa, analisi code
4. **Load balancing**: Riassegnazione dinamica operatori durante la giornata
5. **Priorità utenti**: Gestione utenti con esigenze speciali (es. intolleranze)