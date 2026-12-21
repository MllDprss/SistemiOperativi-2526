# Progetto di Sistemi Operativi (A.A. 2025/2026)

Simulazione di sistemi concorrenti e meccanismi di comunicazione tra processi (IPC) in ambiente POSIX/Linux, accompagnata da una relazione tecnica e da un diagramma interattivo per l'esplorazione teorica e architetturale del progetto.

## Struttura del Repository

• src/ — Codice sorgente dell'applicazione e gestione dei processi/thread.
• include/ — File header con definizioni delle strutture dati, costanti e prototipi.
• input/ — File di configurazione e parametri per i diversi scenari di simulazione.
• Diagramma Interattivo/ — Applicazione web interattiva (sviluppata con il supporto di Claude) per visualizzare l'architettura del sistema e i meccanismi IPC (IPCTeoria.jsx).
• Makefile — Automazione della compilazione del progetto.
• simula.sh — Script Bash per avviare ed eseguire i test di simulazione.
• Relazione.pdf — Documentazione completa con analisi progettuale, scelte implementative e risultati sperimentali.

## Requisiti

• Sistema operativo Linux o ambiente compatibile POSIX (es. WSL su Windows)
• Compilatore gcc e utility make
• Node.js e npm (opzionali, solo per eseguire localmente il diagramma interattivo)

## Compilazione ed Esecuzione

### 1. Clona il repository

```bash
git clone https://github.com/MllDprss/SistemiOperativi-2526.git
cd SistemiOperativi-2526
```

### 2. Compila il progetto tramite `Makefile`

```bash
make
```

### 3. Avvia la simulazione

```bash
chmod +x simula.sh
./simula.sh
```


## Diagramma Interattivo (IPC)

La cartella Diagramma Interattivo contiene una componente sviluppata in React (IPCTeoria.jsx), realizzata con l'ausilio di Claude, pensata per illustrare in modo visuale il funzionamento dei meccanismi di Inter-Process Communication (semafori, code di messaggi, memoria condivisa, pipe) e il flusso di esecuzione tra i processi del progetto.
Per consultare i dettagli tecnici, i grafici prestazionali e l'analisi completa delle sincronizzazioni, fare riferimento al documento Relazione.pdf.

Autori

* [**MllDprss**](https://github.com/MllDprss)
* [**nikmaffi**](https://github.com/nikmaffi)
