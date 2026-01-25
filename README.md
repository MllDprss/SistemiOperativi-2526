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

# Testo 24
Si intende simulare il funzionamento di una mensa studentesca/aziendale. A tal fine sono presenti i seguenti processi e risorse: cassa di pagamento, stazioni di distribuzione cibo, tavoli, bancone del caffè, cassiere, operatori e responsabile mensa, studente/utente.

- Processo responsabile mensa che gestisce la simulazione, e mantiene le statistiche su richieste e servizi erogati dalla mensa. Genera tutti gli altri processi del simulatore.
- Processo operatore stazione primi: eroga i primi piatti. In particolare, dovranno essere implementate le funzionalità per garantire la scelta tra almeno 2 primi piatti ogni giorno. Il tempo medio per erogare il servizio è AVG_SRVC_PRIMI secondi, e dovrà essere usato per generare un tempo casuale di erogazione nell’intorno ±50% del valore indicato.
- Processo operatore stazione secondi: eroga i secondi piatti e i contorni. In particolare, dovranno essere implementate le funzionalità per garantire almeno la scelta tra 2 secondi piatti con relativi contorni ogni giorno. Il tempo medio per erogare il servizio è AVG_SRVC_SECONDI secondi, e dovrà essere usato per generare un tempo casuale di erogazione nell’intorno ±50% del valore indicato.
- Processo operatore stazione coffee: eroga i caffè e il dolce. In particolare, dovranno essere implementate le funzionalità per garantire almeno la scelta tra 4 tipi di caffè (normale, macchiato, decaffeinato, ginseng). Il tempo medio per erogare il servizio è AVG_SRVC_COFFEE secondi, e dovrà essere usato per generare un tempo casuale di erogazione nell’intorno ±80% del valore indicato.

- Processo operatore cassa (cassiere): gestisce i pagamenti degli utenti. Il tempo medio per erogare il servizio è AVG_SRVC_CASSA secondi, e dovrà essere usato per generare un tempo casuale di erogazione nell’intorno ±20% del valore indicato.
- Esistono NOF_WORKERS processi di tipo operatore: hanno un orario di lavoro, ed effettuano pause casuali.
- Processi di tipo utente. In base alla situazione delle code alle varie stazioni di erogazione cibo, l’utente decide in quale coda inserirsi; ottenuto il piatto, decide se procedere alla cassa o passare a un’altra stazione di distribuzione cibo, e poi recarsi alla cassa. Una volta pagati alla cassa i piatti ottenuti, mangia per un tempo
proporzionale al numero di piatti acquistati, e poi torna a casa/ufficio/aula.
– Prima di iniziare a consumare i pasti, gli utenti devono passare a pagare presso la stazione cassa.
- Esistono NOF USERS processi di tipo utente. Il processo utente decide se recarsi in mensa e sceglie cosa mangiare (si veda la descrizione del processo nella sezione 5.5).
- Esistono risorse di tipo stazione di distribuzione cibo e stazioni di refezione (o, meno pomposamente, tavoli); ogni stazione è destinata a fornire un solo tipo di cibo (primo/secondo-contorno/dolce-caffè), oppure a consentire agli utenti di consumare il cibo acquistato. Esiste inoltre un altro tipo di stazione, la stazione cassa.
- Ogni stazione di distribuzione è dotata di un certo numero di postazioni: NOF_WK_SEATS_PRIMI, NOF_WK_SEATS_SECONDI, NOF_WK_SEATS_COFFEE, NOF_WK_SEATS_CASSA.

### Processo responsabile mensa
Il processo responsabile mensa è responsabile dell’avvio della simulazione, della creazione delle risorse di tipo
stazione distribuzione e stazione refezione, dei processi operatore e utente, delle statistiche e della terminazione. Si noti bene che il processo responsabile mensa non si occupa dell’aggiornamento delle statistiche, ma
solo della loro lettura, secondo quanto indicato. All’avvio, il processo responsabile mensa:
- crea NOF WORKERS processi di tipo operatore e operatore cassa, assegnandoli alle stazioni di distribuzione o alle casse, garantendo che nessuna stazione rimanga senza operatore.
- crea NOF USERS processi di tipo utente.
- crea le 4 stazioni distribuzione per primi, secondi, caffè e la cassa.
- crea NOF_WK_SEATS_PRIMI, NOF_WK_SEATS_SECONDI, NOF_WK_SEATS_COFFEE, NOF_WK_SEATS_CASSA risorse di tipo postazione, per la corrispondente stazione di distribuzione.
- crea NOF_TABLE SEATS risorse di tipo stazione refezione.

Successivamente il responsabile mensa avvia la simulazione, che avrà come durata SIM_DURATION giorni, dove
ciascun minuto è simulato dal trascorrere di N_NANO_SECS nanosecondi.
La simulazione deve cominciare solamente quando tutti i processi cassiere, operatore e utente sono stati creati
e hanno terminato la fase di inizializzazione.
Alla fine di ogni giornata, il processo responsabile mensa dovrà stampare le statistiche totali e quelle della
giornata, che comprendono:
- il numero di utenti serviti totali nella simulazione;
- il numero di utenti non serviti totali nella simulazione;
- il numero di utenti serviti in media al giorno;
- il numero di utenti non serviti in media al giorno;
- il numero di piatti distribuiti totali e per tipo (primo, secondo-contorno, dolce-caffè) nella simulazione;
- il numero di piatti avanzati totali e per tipo (primo, secondo-contorno, dolce-caffè) nella simulazione;
- il numero di piatti distribuiti in media (totali e per tipo) al giorno;
- il numero di piatti avanzati in media (totali e per tipo) al giorno;
- il tempo medio (complessivo e su ciascuna stazione) di attesa degli utenti nella simulazione;
- il tempo medio di attesa (complessivo e su ciascuna stazione) degli utenti nella giornata;
- il numero di operatori attivi durante la giornata. Un operatore si considera attivo se è riuscito ad accedere ad una postazione;
- il numero di operatori attivi durante la simulazione;
- il numero medio di pause effettuate nella giornata e il totale di pause effettuate durante la simulazione;
- il ricavo giornaliero;
- il ricavo totale su tutta la simulazione e medio per ciascuna giornata (a fine simulazione).

### Risorse di tipo stazione
All’inizio della giornata, gli operatori sono associati a una stazione (di tipo distribuzione o cassa) dal responsabile mensa che assegna sempre almeno un operatore a ciascuna stazione, e poi utilizza come criterio preferenziale quello di assegnare più operatori a mansioni il cui tempo medio di svolgimento (AVG_SRVC_∗) è più alto. La politica di associazione operatore-servizio è definita dal progettista, e deve essere applicata all’inizio di ogni giornata. Le stazioni di refezione dei primi e dei secondi vengono inizializzate –all’inizio di ogni giorno con un numero pari a AVG_REFILL_PRIMI e AVG_REFILL_SECONDI di porzioni per ciascun tipo di piatto; e poi alimentate, ogni 10 minuti, fino ad un massimo numero di porzioni MAX_PORZIONI_PRIMI e MAX_PORZIONI_SECONDI, uguale per tutti i tipi di piatti. La stazione dolce e caffè ha invece una quantità illimitata di porzioni.

### Processo operatore
All’inizio di ogni giornata lavorativa, l’operatore:
- compete con gli altri operatori per il posto presso la stazione a cui il responsabile mensa l’ha assegnato;
- se ne trova uno, comincia il proprio turno che terminerà alla fine della giornata lavorativa;
- con un massimo di NOF PAUSE volte durante ciascuna giornata, l’operatore può decidere (secondo un criterio scelto dal programmatore) di interrompere il servizio per poi riprendere il proprio compito dopo la pausa.

Non tutti gli operatori possono andare in pausa contemporaneamente: non è consentito agli operatori lasciare la stazione non presidiata (almeno un operatore deve sempre essere attivo). In caso un operatore decida di mettersi in pausa:
    * termina di servire il cliente che stava servendo;
    * lascia libera la stazione occupata;
    * aggiorna le statistiche.

Il processo operatore che al suo arrivo non trova una postazione libera resta in attesa che una postazione si liberi (per una pausa di un altro operatore).

### Processo operatore cassa
Il processo cassiere è responsabile dei pagamenti: gli utenti che si presentano alla cassa indicano quali piatti hanno scelto e se vogliono il caffè, e il cassiere aggiorna il ricavo totale. Il costo di ciascun primo è PRICE_PRIMI, il costo di ciascun secondo è PRICE_SECONDI, e il prezzo del caffè è PRICE_COFFEE.

### Processo utente
I processi di tipo utente si recano presso la mensa. Più in dettaglio, ogni giorno ogni processo utente:
- Stabilisce il menu che vuole acquistare (secondo un criterio stabilito dal progettista); ad esempio legge il file di configurazione menu.txt in cui sono elencate diverse alternative, e contiene almeno due primi e due secondi, oltre a dolce e caffè. Il file di configurazione deve rispettare una sintassi definita dal progettista, e la composizione del menu potrà essere modificata in sede di esame;
- In base alla composizione del menu scelto –che deve includere almeno un primo, un secondo ed eventualmente il dolce-caffè– si reca alle stazioni che forniscono i prodotti desiderati;
- Attende il proprio turno e l’erogazione del piatto presso ciascuna stazione di distribuzione;
- Al momento in cui l’utente sta per essere servito può capitare che il piatto desiderato sia terminato: in questo caso l’utente sceglierà un altro piatto dello stesso tipo (primi o secondi). Se tutti i piatti di quel tipo sono terminati, mangerà solo secondo o solo primo. Se tutti i piatti di entrambi i tipi sono terminati, desiste ed esce;
- Dopo avere ottenuto i piatti scelti, passa in cassa e paga;
- Si siede in una stazione di refezione dove consuma il pasto acquistato. All’interno della mensa esiste un numero di posti complessivo NOF TABLE SEATS: per potersi sedere a un tavolo, l’utente deve verificare che ci sia almeno un posto libero; altrimenti attende che si liberi un posto.

Se al termine della giornata l’utente si trova ancora in coda, abbandona la mensa rinunciando al pasto. Il numero
di utenti che rinunciano è uno dei parametri da monitorare.

### Terminazione
La simulazione termina in una delle seguenti circostanze:
- timeout raggiungimento della durata impostata a SIM_DURATION giorni;
- overload numero di utenti in attesa al termine della giornata maggiore del valore OVERLOAD_THRESHOLD.

Il gruppo di studenti deve produrre e consegnare, nell’archivio contenente il progetto, diverse configurazioni (file config timeout.conf e config overload.conf) in grado di generare la terminazione nei casi sopra descritti. Al termine della simulazione, l’output del programma deve riportare anche la causa di terminazione e le statistiche finali.
