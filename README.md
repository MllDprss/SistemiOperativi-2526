# Progetto di Sistemi Operativi (A.A. 2025/2026) - Università Degli Studi di Torino

Simulazione concorrente di una **mensa** in ambiente POSIX/Linux, realizzata in C con IPC System V (memoria condivisa, semafori, code di messaggi). Include una relazione tecnica e un diagramma interattivo dell'architettura.

## Descrizione

Il processo `responsabile_mensa` crea le risorse IPC, genera i processi `operatore` e `utente` e gestisce il tempo simulato. Gli utenti (alcuni con ticket scontato) attraversano le stazioni di distribuzione, pagano e cercano un posto a sedere. Gli operatori servono le stazioni, effettuano pause e rifornimenti.

**Stazioni:** primi, secondi, caffè, cassa.

**Terminazione:**

- `TIMEOUT`: raggiunta la durata `SIM_DURATION` (giorni simulati).
- `SOVRACCARICO`: utenti in attesa > `OVERLOAD_THRESHOLD`.

Al termine le statistiche vengono salvate in `output/statistiche.csv`.

### Processi

| Eseguibile | Ruolo |
| --- | --- |
| `responsabile_mensa` | Processo principale: parametri, IPC, clock, statistiche, terminazione |
| `operatore` | Serve una stazione, gestisce pause e refill |
| `utente` | Ciclo di vita dell'utente: coda, ordine, pagamento, posto a sedere |
| `terminale` | Due istanze di terminale della simulazione (`<file_chiave> <label>`) |
| `communication_disorder` | Ausiliario: `<file_chiave> STOP_DURATION` |
| `add_new_users` | Ausiliario: `<file_chiave> N_NEW_USERS` |

## Struttura del repository

```text
.
├── src/                    # Sorgenti dei processi e dei moduli IPC
├── include/                # Header (strutture dati, IPC, utility)
│   └── ipc/                # Wrapper per code, semafori, memoria condivisa
├── input/                  # Configurazioni, menu e chiave ftok
│   ├── config_dati.conf       # Scenario bilanciato
│   ├── config_overload.conf   # Scenario che termina per sovraccarico
│   ├── config_timeout.conf    # Scenario che termina per timeout
│   ├── menu.txt
│   └── token.key
├── Diagramma Interattivo/  # Web app React + Vite (mensa-diagram)
├── Makefile
├── simula.sh               # Esegue ripetutamente i tre scenari
└── Relazione.pdf           # Analisi progettuale e risultati
```

## Requisiti

- Linux o ambiente POSIX (es. WSL)
- `gcc` e `make`
- Node.js e npm (solo per il diagramma interattivo)

## Compilazione ed esecuzione

```bash
git clone https://github.com/MllDprss/SistemiOperativi-2526.git
cd SistemiOperativi-2526
make
```

| Comando | Azione |
| --- | --- |
| `make` / `make release` | Compila con `-O2` |
| `make debug` | Compila con simboli di debug e AddressSanitizer |
| `make run` | Avvia lo scenario `config_dati.conf` |
| `make overload` | Avvia lo scenario `config_overload.conf` |
| `make timeout` | Avvia lo scenario `config_timeout.conf` |
| `make status` | Mostra risorse IPC e processi attivi |
| `make free` | Rimuove tutte le risorse IPC e termina i processi rimasti |
| `make clean` | Elimina `obj/`, `bin/`, `output/` |

Avvio manuale:

```bash
./bin/responsabile_mensa input/token.key input/config_dati.conf input/menu.txt
```

### Test ripetuti

```bash
chmod +x simula.sh
./simula.sh
```

Esegue 5000 volte i tre scenari. Gli errori vanno in `error-gen.txt`, `error-ovr.txt`, `error-tim.txt`.

> Se una simulazione termina in modo anomalo, eseguire `make free` per liberare le risorse IPC.

## Configurazione

Formato dei file `.conf`: `PARAMETRO: valore ; commento`.

| Parametro | Descrizione |
| --- | --- |
| `SIM_DURATION` | Durata in giorni (1–90) |
| `N_NANO_SECS` | Nanosecondi reali per un minuto simulato |
| `OVERLOAD_THRESHOLD` | Soglia utenti in attesa (0–500) |
| `NOF_WORKERS` | Numero di operatori (4–50) |
| `NOF_PAUSE` | Pause giornaliere per operatore (0–10) |
| `NOF_USERS` | Numero di utenti (1–250) |
| `MAX_USERS_PER_GROUP` | Dimensione massima dei gruppi (2–10) |
| `NOF_TABLE_SEATS` | Posti a sedere (10–500) |
| `AVG_SRVC_TICKET` | Tempo medio di timbratura (s) |
| `NOF_WK_SEATS_{PRIMI,SECONDI,COFFEE,CASSA}` | Postazioni per stazione (1–20) |
| `AVG_SRVC_{PRIMI,SECONDI,COFFEE,CASSA}` | Tempo medio di servizio (5–1200 s) |
| `AVG_REFILL_TIME` | Tempo medio di refill (s) |
| `AVG_REFILL_{PRIMI,SECONDI}` | Porzioni medie per refill (1–100) |
| `MAX_PORZIONI_{PRIMI,SECONDI}` | Porzioni massime in stazione (1–1000) |
| `PRICE_{PRIMI,SECONDI,COFFEE}` | Prezzi (0.01–50.0) |
| `DISCOUNT_PERCENT` | Sconto utenti con ticket |

### Scenari forniti

| Parametro | `config_dati` | `config_overload` | `config_timeout` |
| --- | :---: | :---: | :---: |
| `SIM_DURATION` | 3 | 2 | 5 |
| `NOF_WORKERS` | 15 | 12 | 20 |
| `NOF_USERS` | 200 | 250 | 80 |
| `NOF_TABLE_SEATS` | 45 | 25 | 80 |
| `OVERLOAD_THRESHOLD` | 100 | 40 | 200 |

## Diagramma interattivo

Web app React + Vite in `Diagramma Interattivo/mensa-diagram` che illustra l'architettura IPC, il ciclo di vita dell'utente e il codice.

```bash
cd "Diagramma Interattivo/mensa-diagram"
# installa le dipendenze se necessario e avvia Vite
make
```

In alternativa: `npm install && npm run dev`.

## Relazione

[`Relazione.pdf`](Relazione.pdf): scelte progettuali, sincronizzazione, risultati sperimentali.

## Autori

- [MllDprss](https://github.com/MllDprss)
- [nikmaffi](https://github.com/nikmaffi)
