# RELAZIONE (BRUTTA BRUTTA)

## Dessert = dolci / caffè

## Miglioramento della comunicazione delle risorse IPC
Prima passavamo gli id dei semafori, memorie, code direttamente agli argomenti dei processi
ma risulta complicato se ci dimentichiamo/vogliamo togliere qualche IPC. abbiamo sostituito 
gli id con la generazione della chiave con ftok(), file_path passato con argv comune e id
definiti in header globale per differenziare le risorse IPC.

## Semplificazione dell'utilizzo di memorie condivise

Abbiamo sviluppato delle API che semplificano la gestione delle memorie condivise.
L'API internamente alloca un semaforo binario in mutua esclusione che
controllo l'accesso alla memoria condivisa, utilizzando `shmem_read` e
`shmem_write` l'API tenta di effettuare una lock sul semaforo interno
effettua la scrittura/lettura e poi libera la risorsa.

## Evitare deadlock in `sem_wait_zero()`
Prima usavamo `semtimedop()` che ha una funzione di timeout integrata, ma non era
portabile al di fuori di GNU/Linux, abbiamo utilizzato la funzione `alarm()`
con `signal(SIGALARM, void_handler)`.

## Compilazione con ottimizzazioni (-O2)
Prima non compilava, ora sì perchè non mettevo il terminatore NULL
in argv

## Gestione dei Log
Gestione dei log colorati per distinguere meglio i processi e gli errori.


# TODO

- [ ] Creare mem condivise per statistiche, menù, singole stazioni.
- [ ] Semaforo contatore per i tavoli?

# DOMANDE

- [X] Cosa sono AVG_REFILL_PRIMI e SECONDI: Valori medi o numero esatto di porzioni? `Quello che vogliamo`
- [X] Come lo calcoliamo il tempo per il refill (avviene immediatamente o ci vuole del tempo per refillare)? `Come vogliamo, possiamo aggiungere un parametro`
- [X] AVG_REFILL_PRIMI può essere > MAX_PORZIONI_PRIMI `Sì mannaggia`
- [X] Possiamo usare semtimedop? Ci serve per evitare che il processo RESPONSABILE MENSA vada in deadlock. `Beh Sì...ma in realtà no.`
- [X] Le risorse non posso essere pensate come processi vero (lanciate con execve)? Tipo la stazione di distribuzione. Gli header file possono esistere senza un file .c corrispondente? `Meglio di no. Sì possono NON avere un file.c`
- [X] AVG_SRCV_* deve essere generato ogni giorno o solo all'inizio della simulazione? `Va generato ogni volta che viene servito un utente`