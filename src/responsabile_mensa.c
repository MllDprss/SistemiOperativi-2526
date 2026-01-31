#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

// --- MACRO RESPONSABILE ---
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 22
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS NUM_STAZIONI_DISTRIBUZIONE
// Numero minimo di nanosecondi in un minuto di simulazione
#define MIN_N_NANO_SECS 60

// --- ENUM ---
// Enum usata per gli errori di crea_sub_processo
typedef enum {
    SP_SUCCESS = 0,
    SP_FORK_ERR,
    SP_EXECVE_ERR
} sperr_t;

// --- GLOBALI ---
// Parametri della simulazione
int SIM_DURATION = -1;
int N_NANO_SECS = -1;
int OVERLOAD_THRESHOLD = -1;

int NOF_WORKERS = -1;
int NOF_USERS = -1;
int NOF_WK_SEATS_PRIMI = -1;
int NOF_WK_SEATS_SECONDI = -1;
int NOF_WK_SEATS_COFFEE = -1;
int NOF_WK_SEATS_CASSA = -1;
int NOF_TABLE_SEATS = -1;
int NOF_PAUSE = -1;

int AVG_SRVC_PRIMI = -1;
int AVG_SRVC_SECONDI = -1;
int AVG_SRVC_COFFEE = -1;
int AVG_SRVC_CASSA = -1;

int AVG_REFILL_PRIMI = -1;
int MAX_PORZIONI_PRIMI = -1;

int AVG_REFILL_SECONDI = -1;
int MAX_PORZIONI_SECONDI = -1;

double PRICE_PRIMI = -1;
double PRICE_SECONDI = -1;
double PRICE_COFFEE = -1;

// Array delle stazioni di distribuzione
Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

// Process group id dei processi figli
pid_t pgid_operatori = 0;
pid_t pgid_utenti = 0;

// Path del file per la generazione della chiave
char *ftok_file_path = NULL;

Statistiche stat;

// --- RISORSE IPC ---
// Id delle code messaggi
int id_mqueue_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_table_seats = -1;

// Id dei semafori
int id_sem_ctrl_operatori = -1; // Controllo su inizializzazione e terminazione
int id_sem_ctrl_utenti = -1;    // Controllo su inizializzazione e terminazione
int id_sem_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_sem_table_seats = -1;

// Segmenti di memoria condivisa
shmem_seg shmem_stat = {-1, (void *)-1, 0, -1};
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};
shmem_seg shmem_par_aux = {-1, (void *)-1, 0, -1};

// --- FUNZIONI ---
// Funzione che intercetta i segnali
void signal_handler(int sig) {
    if(sig == SIGTSTP) {
        LOG_ERROR("RESPONSABILE MENSA", "Non mi e' consentito andare in pausa!");
        return;
    }

    char *str_sig = NULL;

    switch(sig) {
        case SIGINT:
            str_sig = "SIGINT";
            break;
        case SIGTERM:
            str_sig = "SIGTERM";
            break;
        case SIGQUIT:
            str_sig = "SIGQUIT";
            break;
        case SIGHUP:
            str_sig = "SIGHUP";
            break;
        case SIGSEGV:
            str_sig = "SIGSEGV";
            break;
        case SIGBUS:
            str_sig = "SIGBUS";
            break;
        case SIGABRT:
            str_sig = "SIGABRT";
            break;
        default:
            break;
    }

    if(sig == SIG_FIGLIO_INT) {
        LOG_ERROR("RESPONSABILE MENSA", "Un processo figlio si e' interrotto inaspettatamente! Terminazione simulazione e rilascio risorse IPC!");
    } else {
        LOG_ERROR("RESPONSABILE MENSA", "Intercettato %s. Terminazione simulazione e rilascio risorse IPC!", str_sig);
    }

    kill(-pgid_operatori, SIGKILL);
    kill(-pgid_utenti, SIGKILL);

    exit(EXIT_FAILURE);
}

// Apertura del file
int apertura_file(FILE **file, char const *name, char *method) {
    *file = fopen(name, method);

    if(!*file) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'apertura del file <%s>!", name);
        return 0;
    }

    return 1;
}

// Chiusura del file
int chiusura_file(FILE *file) {
    if(fclose(file) == EOF) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile chiudere il file!");
        return 0;
    }

    return 1;
}

// Imposta il valore di un parametro ad un valore intero
// p_count e' necessario per contare quanti parametri sono stati settati,
// per controllo validita'.
int set_parametro_int(int *p, int value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Imposta il valore di un parametro ad un valore reale
// p_count e' necessario per contare quanti parametri sono stati settati,
// per controllo validita'.
int set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Legge il file di input contenete i parametri e inizializza gli stessi.
// Parsing effettuato con strtok.
int recupero_dati(FILE *file){
    char line[MAX_LINE_LEN];
    char *parameter, *str_value;
    double value;

    size_t parameter_count = 0;

    while(fgets(line, MAX_LINE_LEN, file)) {
        // -- PULIZIA PER WIN --
        // Rimuoviamo i caratteri di a capo (\n e \r) indipendentemente dal sistema operativo
        size_t line_len = strlen(line);
        while(line_len > 0 && (line[line_len - 1] == '\n' || line[line_len - 1] == '\r')) {
            line[line_len - 1] = '\0';
            line_len--;
        }
        // ----------------------

        parameter = strtok(line, ": ");
        str_value = strtok(NULL, ": ");

        // Linea mal formattata
        if(!parameter || !str_value) {
            continue;
        }

        // Conversione del valore del parametro in numero reale (anche per gli interi
        // per evitare ridondanza di codice)
        if(!string_to_real(str_value, &value)) {
            LOG_ERROR("RESPONSABILE MENSA", "Valore del parametro <%s> non valido!", parameter);
            return 0;
        }

        // Filtraggio parametri ed impostazione dei valori
        if(strequals(parameter, "SIM_DURATION")) {
            if(!set_parametro_int(&SIM_DURATION, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "N_NANO_SECS")) {
            if(!set_parametro_int(&N_NANO_SECS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "OVERLOAD_THRESHOLD")) {
            if(!set_parametro_int(&OVERLOAD_THRESHOLD, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WORKERS")) {
            if(!set_parametro_int(&NOF_WORKERS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_USERS")) {
            if(!set_parametro_int(&NOF_USERS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_PRIMI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_SECONDI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_COFFEE")) {
            if(!set_parametro_int(&NOF_WK_SEATS_COFFEE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_WK_SEATS_CASSA")) {
            if(!set_parametro_int(&NOF_WK_SEATS_CASSA, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_TABLE_SEATS")) {
            if(!set_parametro_int(&NOF_TABLE_SEATS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "NOF_PAUSE")) {
            if(!set_parametro_int(&NOF_PAUSE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_PRIMI")) {
            if(!set_parametro_int(&AVG_SRVC_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_SECONDI")) {
            if(!set_parametro_int(&AVG_SRVC_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_COFFEE")) {
            if(!set_parametro_int(&AVG_SRVC_COFFEE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_SRVC_CASSA")) {
            if(!set_parametro_int(&AVG_SRVC_CASSA, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_REFILL_PRIMI")) {
            if(!set_parametro_int(&AVG_REFILL_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "MAX_PORZIONI_PRIMI")) {
            if(!set_parametro_int(&MAX_PORZIONI_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "AVG_REFILL_SECONDI")) {
            if(!set_parametro_int(&AVG_REFILL_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "MAX_PORZIONI_SECONDI")) {
            if(!set_parametro_int(&MAX_PORZIONI_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "PRICE_PRIMI")) {
            if(!set_parametro_double(&PRICE_PRIMI, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "PRICE_SECONDI")) {
            if(!set_parametro_double(&PRICE_SECONDI, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "PRICE_COFFEE")) {
            if(!set_parametro_double(&PRICE_COFFEE, value, parameter, &parameter_count)) {
                return 0;
            }
        } else {
            LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> non identificato!", parameter);
            return 0;
        }
    }

    // Controllo che tutti i parametri necessaria siano stati inizializzati
    if(parameter_count != PARAMETER_NUM) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti i parametri!");
        return 0;
    }

    return 1;
}

// Controlla che il valore dei parametri letti sia corretto
int controllo_parametri(void) {
    // Controllo sulla durata della simulazione
    if(SIM_DURATION <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di giorni della simulazioni insufficiente!");
        return 0;
    }

    // Controllo sul numero di durata (ns) dei minuti
    if(N_NANO_SECS < MIN_N_NANO_SECS) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in nanosecondi, della durata di un minuto insufficiente!");
        return 0;
    }

    // Controllo sul valore di soglia degli utenti in attesa
    if(OVERLOAD_THRESHOLD < 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore della soglia di sovraccarico non valido!");
        return 0;
    }

    //Controllo sul numero minimo di lavoratori
    if(NOF_WORKERS < MIN_NOF_WORKERS) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di operatori insufficiente per coprire tutte le postazioni!");
        return 0;
    }

    //Controllo sul numero minimo di utenti
    if(NOF_USERS <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di utenti insufficiente!");
        return 0;
    }

    // Controllo sul numero di posti di lavoro per gli operatori
    if(NOF_WK_SEATS_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione primi insufficiente!");
        return 0;
    }
    if(NOF_WK_SEATS_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione secondi insufficiente!");
        return 0;
    }
    if(NOF_WK_SEATS_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione dessert insufficiente!");
        return 0;
    }
    if(NOF_WK_SEATS_CASSA <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione cassa insufficiente!");
        return 0;
    }

    // Controllo valore numero di tavoli
    if(NOF_TABLE_SEATS <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di tavoli insufficiente!");
        return 0;
    }

    // Controllo del valore di pause giornaliere
    if(NOF_PAUSE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di pause giornaliere insufficiente!");
        return 0;
    }

    // Controllo dei valori medi per tipologia servizio
    if(AVG_SRVC_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in minuti, tempo medio erogazione primi insufficiente!");
        return 0;
    }
    if(AVG_SRVC_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in minuti, tempo medio erogazione secondi insufficiente!");
        return 0;
    }
    if(AVG_SRVC_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in minuti, tempo medio erogazione dessert insufficiente!");
        return 0;
    }
    if(AVG_SRVC_CASSA <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in minuti, tempo medio erogazione cassa insufficiente!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero PRIMI
    if(MAX_PORZIONI_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore massimo rifornimento giornaliero primi insufficiente!");
        return 0;
    }
    if(AVG_REFILL_PRIMI <= 1) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore rifornimento periodico primi non valido!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero SECONDI
    if(MAX_PORZIONI_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore massimo rifornimento giornaliero secondi insufficiente!");
        return 0;
    }
    if(AVG_REFILL_SECONDI <= 1) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore rifornimento periodico secondi non valido!");
        return 0;
    }

    // Controllo valori dei prezzi
    if(PRICE_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo primi insufficiente!");
        return 0;
    }
    if(PRICE_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo secondi insufficiente!");
        return 0;
    }
    if(PRICE_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo dessert insufficiente!");
        return 0;
    }

    return 1;
}

// Legge il file menu.txt (argv[2]) e popola la struct Menu
int leggi_menu(FILE *file_menu) {
    char line[MAX_LINE_LEN];
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci, 3: caffe'
    int categoria_corrente = -1;

    stazioni[TS_PRIMI].num_piatti = 0;
    stazioni[TS_SECONDI].num_piatti = 0;
    stazioni[TS_DESSERT].num_dolci = 0;
    stazioni[TS_DESSERT].num_caffe = 0;

    while(fgets(line, MAX_LINE_LEN, file_menu)) {
        
        // --- PULIZIA --------------------------
        // Rimuove sia \n (Linux/Mac) che \r (Windows)
        size_t line_len = strlen(line);
        while(line_len > 0 && (line[line_len - 1] == '\n' || line[line_len - 1] == '\r')) {
            line[line_len - 1] = '\0';
            line_len--;
        }
        // --------------------------------------
        
        /*// Rimozione \n alla fine della linea
        size_t line_len = strlen(line);
        if(line[line_len - 1] == '\n') {
            line[line_len - 1] = '\0';
        }*/

        // Linea vuota
        if(strequals(line, "")) {
            continue;
        }

        // Filtro gli header e i piatti nel menu
        if(line[0] == '-') {
            // Verifica ordine corretto della tipologia dei piatti
            if(strequals(line, "- PRIMI -")) {
                if(categoria_corrente != -1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria primi duplicata o in posizione errata!");
                    return 0;
                }

                categoria_corrente = 0;
            } else if(strequals(line, "- SECONDI -")) {
                if(categoria_corrente != 0) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria secondi duplicata, in posizione errata o categoria primi mancante!");
                    return 0;
                }

                categoria_corrente = 1;
            } else if(strequals(line, "- DOLCI -")) {
                if(categoria_corrente != 1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria dolci duplicata, in posizione errata o categoria secondi mancante!");
                    return 0;
                }

                categoria_corrente = 2;
            } else if(strequals(line, "- CAFFE' -")) {
                if(categoria_corrente != 2) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria caffe' duplicata, in posizione errata o categoria dolci mancante!");
                    return 0;
                }

                categoria_corrente = 3;
            } else {
                LOG_ERROR("RESPONSABILE MENSA", "Categoria <%s> non valida o mal formattata!", line);
                return 0;
            }
        } else {
            switch(categoria_corrente) {
                case 0:
                    if(stazioni[TS_PRIMI].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di primi raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_PRIMI].piatti[stazioni[TS_PRIMI].num_piatti], line);
                    stazioni[TS_PRIMI].quant[stazioni[TS_PRIMI].num_piatti] = 0;
                    stazioni[TS_PRIMI].num_piatti++;
                    break;

                case 1:
                    if(stazioni[TS_SECONDI].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di secondi raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_SECONDI].piatti[stazioni[TS_SECONDI].num_piatti], line);
                    stazioni[TS_SECONDI].quant[stazioni[TS_SECONDI].num_piatti] = 0;
                    stazioni[TS_SECONDI].num_piatti++;
                    break;

                case 2:
                    if(stazioni[TS_DESSERT].num_dolci >= MAX_DOLCI) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di dolci raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_DESSERT].dolci[stazioni[TS_DESSERT].num_dolci], line);
                    stazioni[TS_DESSERT].quant_dolci[stazioni[TS_DESSERT].num_dolci] = QT_INFINITA_PIATTI;
                    stazioni[TS_DESSERT].num_dolci++;
                    break;

                case 3:
                    if(stazioni[TS_DESSERT].num_caffe >= MAX_CAFFE) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di caffe' raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_DESSERT].caffe[stazioni[TS_DESSERT].num_caffe], line);
                    stazioni[TS_DESSERT].quant_caffe[stazioni[TS_DESSERT].num_caffe] = QT_INFINITA_PIATTI;
                    stazioni[TS_DESSERT].num_caffe++;
                    break;

                // Piatti senza categoria
                default:
                    LOG_ERROR("RESPONSABILE MENSA", "Individuati dei piatti non categorizzati!");
                    return 0;
                    break;
            }
        }
    }

    // Controllo numero di categorie esatte
    if(categoria_corrente != 3) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di categorie errato!");
        return 0;
    }

    // Controllo numero minimo di piatti per categoria
    if(stazioni[TS_PRIMI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero primi insufficiente!");
        return 0;
    }
    if(stazioni[TS_SECONDI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero secondi insufficiente!");
        return 0;
    }
    if(stazioni[TS_DESSERT].num_dolci < MIN_DISHES_DESSERT) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero dolci insufficiente!");
        return 0;
    }
    if(stazioni[TS_DESSERT].num_caffe < MIN_DISHES_DESSERT) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero caffe' insufficiente!");
        return 0;
    }

    return 1;
}

// Effettua una fork() su operatore mensa e esegue, il processo specificato, con execve
// Tutti i processi dello stesso tipo vengono messi nello stesso process group
sperr_t crea_sub_processo(const char *process, char *const *argv, pid_t *pgid) {
    pid_t pid = fork();
    switch(pid) {
        case -1:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile forkare il processo responsabile mensa!");
            return SP_FORK_ERR;

        case 0:
            setpgid(pid, *pgid);
            execve(process, argv, NULL);
            return SP_EXECVE_ERR;

        default:
            setpgid(pid, *pgid);

            if(*pgid == 0) {
                *pgid = pid;
            }

            waitpid(pid, NULL, WUNTRACED);
    }

    return SP_SUCCESS;
}

// Funzione che crea un processo di tipo operatore
int crea_processo_operatore(int stazione) {
    char tipologia_stazione[MAX_LINE_LEN];
    snprintf(tipologia_stazione, MAX_LINE_LEN, "%d", (TipoStazione)(stazione % NUM_STAZIONI_DISTRIBUZIONE));

    char *argv_operatore[ARG_COUNT_OPERATORE + 1] = {
        "operatore",
        ftok_file_path,
        tipologia_stazione,
        NULL
    };

    switch(crea_sub_processo("./bin/operatore", argv_operatore, &pgid_operatori)) {
        case SP_SUCCESS:
            break;
        case SP_EXECVE_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare OPERATORE!");
            return 0;
        default:
            return 0;
    }

    return 1;
}

// Crea i processi di tipo operatore e gli assegna in base alla priorita' delle stazioni di distribuzione
int inizializza_operatori(void) {
    // Assegnazione numero minimo di lavoratori per coprire tutte le postazioni
    int restanti = NOF_WORKERS - MIN_NOF_WORKERS;
    for(int k = 0; k < MIN_NOF_WORKERS; k++) {
        if(!crea_processo_operatore(k)) {
            return 0;
        }
    }

    // Assegnazione lavoratori restanti in base alla priorita'
    double prior[NUM_STAZIONI_DISTRIBUZIONE] = {
        AVG_SRVC_PRIMI, AVG_SRVC_SECONDI, AVG_SRVC_COFFEE, AVG_SRVC_CASSA
    };
    double somma_prior = 0;
    for(int k = 0; k < NUM_STAZIONI_DISTRIBUZIONE; k++) {
        somma_prior += prior[k];
    }

    int operatori_assegnati = 0;
    double scarti[NUM_STAZIONI_DISTRIBUZIONE];
    for(int k = 0; k < NUM_STAZIONI_DISTRIBUZIONE; k++) {
        double quota = restanti * prior[k] / somma_prior;
        for(int j = 0; j < (int)quota; j++) {
            if(!crea_processo_operatore(k)) {
                return 0;
            }
        }
        scarti[k] = quota - (int)quota;
        operatori_assegnati += (int)quota;
    }

    restanti -= operatori_assegnati;
    for(int k = 0; k < restanti; k++) {
        int max_idx = 0;
        for(int j = 1; j < NUM_STAZIONI_DISTRIBUZIONE; j++) {
            if(scarti[j] > scarti[max_idx]) {
                max_idx = j;
            }
        }

        if(!crea_processo_operatore(max_idx)) {
            return 0;
        }

        scarti[max_idx] = -1;
    }

    return 1;
}

// Crea i processi di tipo utente
int inizializza_utenti(void) {
    for(int k = 0; k < NOF_USERS; k++) {
        char *argv_utente[ARG_COUNT_UTENTE + 1] = {
            "utente",
            ftok_file_path,
            NULL
        };

        switch(crea_sub_processo("./bin/utente", argv_utente, &pgid_utenti)) {
            case SP_SUCCESS:
                break;
            case SP_EXECVE_ERR:
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare UTENTE!");
                return 0;
            default:
                return 0;
        }
    }

    return 1;
}

// Rifornisce le scorte di primi e di secondi
int refill_stazioni_primi_secondi(const SimClock *clock) {
    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere dalla memoria condivisa delle stazioni!");
        return 0;
    }

    int refill = 0;
    for(int k = 0; k < stazioni[TS_PRIMI].num_piatti; k++) {
        if(stazioni[TS_PRIMI].quant[k] < MAX_PORZIONI_PRIMI) {
            stazioni[TS_PRIMI].quant[k] += genera_valore_intervallo(AVG_REFILL_PRIMI, 20);
            refill = 1;
        }
    }

    if(refill) {
        LOG_RSP("(%02d:%02d) Effettuato refill nella stazione PRIMI!" , get_clock_hours(clock), get_clock_minutes(clock));
    }

    refill = 0;
    for(int k = 0; k < stazioni[TS_SECONDI].num_piatti; k++) {
        if(stazioni[TS_SECONDI].quant[k] < MAX_PORZIONI_SECONDI) {
            stazioni[TS_SECONDI].quant[k] += genera_valore_intervallo(AVG_REFILL_SECONDI, 20);
            refill = 1;
        }
    }

    if(refill) {
        LOG_RSP("(%02d:%02d) Effettuato refill nella stazione SECONDI!" , get_clock_hours(clock), get_clock_minutes(clock));
    }

    for(int k = 0; k < stazioni[TS_DESSERT].num_dolci ; k++) {
        stazioni[TS_DESSERT].quant_dolci[k] = QT_INFINITA_PIATTI;
    }
    for(int k = 0; k < stazioni[TS_DESSERT].num_caffe ; k++) {
        stazioni[TS_DESSERT].quant_caffe[k] = QT_INFINITA_PIATTI;
    }

    if(shmem_write(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria condivisa delle stazioni!");
        return 0;
    }

    return 1;
}

void inizializza_memoria_stazioni(void) {
    stazioni[TS_PRIMI].tipo = TS_PRIMI;
    stazioni[TS_PRIMI].tempo_medio_servizio = AVG_SRVC_PRIMI;
    stazioni[TS_PRIMI].posti_lavoro_totali = NOF_WK_SEATS_PRIMI;
    stazioni[TS_PRIMI].max_porzioni = MAX_PORZIONI_PRIMI;

    stazioni[TS_SECONDI].tipo = TS_SECONDI;
    stazioni[TS_SECONDI].tempo_medio_servizio = AVG_SRVC_SECONDI;
    stazioni[TS_SECONDI].posti_lavoro_totali = NOF_WK_SEATS_SECONDI;
    stazioni[TS_SECONDI].max_porzioni = MAX_PORZIONI_SECONDI;

    stazioni[TS_DESSERT].tipo = TS_DESSERT;
    stazioni[TS_DESSERT].tempo_medio_servizio = AVG_SRVC_COFFEE;
    stazioni[TS_DESSERT].posti_lavoro_totali = NOF_WK_SEATS_COFFEE;
    stazioni[TS_DESSERT].max_porzioni = QT_INFINITA_PIATTI;

    stazioni[TS_CASSA].tipo = TS_CASSA;
    stazioni[TS_CASSA].tempo_medio_servizio = AVG_SRVC_CASSA;
    stazioni[TS_CASSA].posti_lavoro_totali = NOF_WK_SEATS_CASSA;
    stazioni[TS_CASSA].ricavo_totale = 0;
    stazioni[TS_CASSA].prezzo_primi = PRICE_PRIMI;
    stazioni[TS_CASSA].prezzo_secondi = PRICE_SECONDI;
    stazioni[TS_CASSA].prezzo_dessert = PRICE_COFFEE;
}

// Inizializza tutte le risorse IPC necessarie (semafori, code di messaggi, segmenti di memoria condivisa)
int inizializza_risorse_ipc(void) {
    // -- CODE DI MESSAGGI --
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_utenti[s] = mqueue_create(ftok_file_path, GET_MQUEUE_UTENTI_FTOK_ID(s));
        if(id_mqueue_utenti[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare coda messaggi UTENTI (stazione %s)!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_mqueue_operatori[s] = mqueue_create(ftok_file_path, GET_MQUEUE_OPERATORI_FTOK_ID(s));
        if(id_mqueue_operatori[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare coda messaggi OPERATORI (stazione %s)!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // Creazione della coda di messaggi delle stazioni di refezione
    id_mqueue_table_seats = mqueue_create(ftok_file_path, ID_MQUEUE_TABLE_SEATS);
    if(id_mqueue_table_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare coda messaggi stazioni di refezione!");
        return 0;
    }

    // -- SEMAFORI --
    // Creazione e inizializzazione del semaforo controllo operatori
    id_sem_ctrl_operatori = sem_create(1, ftok_file_path, ID_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo OPERATORI!");
        return 0;
    }

    switch(sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS)) {
        case SEM_SUCCESS:
            break;
        case SEM_RANGE_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Numero di OPERATORI troppo elevato!");
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo OPERATORI!");
            return 0;
    }

    // Creazione e inizializzazione del semaforo di controllo utenti
    id_sem_ctrl_utenti = sem_create(1, ftok_file_path, ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo UTENTI!");
        return 0;
    }

    switch(sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS)) {
        case SEM_SUCCESS:
            break;
        case SEM_RANGE_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Numero di UTENTI troppo elevato!");
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo UTENTI!");
            return 0;
    }

    // Creazione dei semaforo controllo postazioni di lavoro/servizio delle stazioni
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        int num_sem = 0;

        switch(s) {
            case TS_PRIMI:
                num_sem = NOF_WK_SEATS_PRIMI;
                break;
            case TS_SECONDI:
                num_sem = NOF_WK_SEATS_SECONDI;
                break;
            case TS_DESSERT:
                num_sem = NOF_WK_SEATS_COFFEE;
                break;
            case TS_CASSA:
                num_sem = NOF_WK_SEATS_CASSA;
                break;
            default:
                break;
        }

        id_sem_seats_operatori[s] = sem_create(num_sem, ftok_file_path, GET_SEM_SEATS_OPERATORI_FTOK_ID(s));
        if(id_sem_seats_operatori[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo posti di lavoro (stazione %s)!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_sem_srvc_utenti[s] = sem_create(num_sem, ftok_file_path, GET_SEM_SRVC_UTENTI_FTOK_ID(s));
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo posti di servizio (stazione %s)!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // Creazione semaforo di controllo posti dei tavoli
    id_sem_table_seats = sem_create(NOF_TABLE_SEATS, ftok_file_path, ID_SEM_TABLE_SEATS);
    if(id_sem_table_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo dei posti alle stazioni di refezione!");
        return 0;
    }

    // -- SEGMENTI DI MEMORIA CONDIVISA --
    // Creazione e inizializzazione del segmento di memoria per le statistiche
    if(shmem_create(1, sizeof(Statistiche), ftok_file_path, ID_SHMEM_STAT, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare il segmento di memoria delle statistiche!");
        return 0;
    }
    inizializzazione_statistiche(&stat);
    if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare le statistiche!");
        return 0;
    }

    // Creazione del segmento di memoria dello stato della simulazione
    if(shmem_create(1, sizeof(int), ftok_file_path, ID_SHMEM_SSTATUS, &shmem_sstatus) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibili creare il segmento di memoria dello stato della simulazione!");
        return 0;
    }

    // Creazione e inizializzazione del segmento di memoria per le stazioni
    if(shmem_create(NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), ftok_file_path, ID_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare il segmento di memoria delle stazioni!");
        return 0;
    }
    inizializza_memoria_stazioni();
    LOG_RSP("Tutte le stazioni sono state inizializzate!");
    if(shmem_write(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nel segmento di memoria delle stazioni!");
        return 0;
    }

    // Creazione e inizializzazione memoria dei parametri ausiliari
    if(shmem_create(1, sizeof(AuxParams), ftok_file_path, ID_SHMEM_AUX_PAR, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare il segmento di memoria dei parametri ausiliari!");
        return 0;
    }
    AuxParams aux = {
        .n_nano_secs = N_NANO_SECS,
        .overload_threshold = OVERLOAD_THRESHOLD,
        .nof_pause = NOF_PAUSE,
        .nof_table_seats = NOF_TABLE_SEATS
    };
    if(shmem_write(&aux, 1, sizeof(AuxParams), &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nel segmento di memoria dei parametri ausiliari!");
        return 0;
    }

    return 1;
}

// Funzione che libera tutte le risorse: heap, IPC, file, ...
void free_all_resources(void) {
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        if(id_mqueue_utenti[s] != -1) {
            if(mqueue_destroy(id_mqueue_utenti[s]) != MQUEUE_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere la coda messaggi degli UTENTI (stazione %s)!", STAZIONE_TO_STR(s));
            } 
        }

        if(id_mqueue_operatori[s] != -1) {
            if(mqueue_destroy(id_mqueue_operatori[s]) != MQUEUE_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere la coda messaggi degli OPERATORI (stazione %s)!", STAZIONE_TO_STR(s));
            } 
        }
    }

    if(id_mqueue_table_seats != -1) {
        if(mqueue_destroy(id_mqueue_table_seats) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere la coda di messaggi delle stazioni di refezione!");
        }
    }

    if(id_sem_ctrl_operatori != -1) {
        if(sem_destroy(id_sem_ctrl_operatori) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo OPERATORI!");
        }
    }

    if(id_sem_ctrl_utenti != -1) {
        if(sem_destroy(id_sem_ctrl_utenti) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo UTENTI!");
        }
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        if(id_sem_seats_operatori[s] != -1) {
            if(sem_destroy(id_sem_seats_operatori[s]) != SEM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo posti di lavoro (stazione %s)!", STAZIONE_TO_STR(s));
            }
        }

        if(id_sem_srvc_utenti[s] != -1) {
            if(sem_destroy(id_sem_srvc_utenti[s]) != SEM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo posti di servizio (stazione %s)!", STAZIONE_TO_STR(s));
            }
        }
    }

    if(id_sem_table_seats != -1) {
        if(sem_destroy(id_sem_table_seats) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo posti delle stazioni di refezione!");
        }
    }

    if(shmem_stat.id != -1) {
        if(shmem_destroy(&shmem_stat) != SHM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il segmento di memoria delle statistiche!");
        }
    }

    if(shmem_stazioni.id != -1) {
        if(shmem_destroy(&shmem_stazioni) != SHM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il segmento di memoria delle stazioni!");
        }
    }

    if(shmem_sstatus.id != -1) {
        if(shmem_destroy(&shmem_sstatus) != SHM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il segmento di memoria dello stato della simulazione!");
        }
    }

    if(shmem_par_aux.id != -1) {
        if(shmem_destroy(&shmem_par_aux) != SHM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il segmento di memoria dei parametri ausiliari!");
        }
    }

    LOG_RSP("Tutte le risorse IPC sono state distrutte!");
}

// Conta i piatti avanzati e aggiorna le statistiche
int conta_piatti_avanzati(void) {
    Statistiche stat;
    
    if(shmem_read(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere le statistiche!");
        return 0;
    }
    
    if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere le stazioni!");
        return 0;
    }
    
    // PRIMI
    for(int i = 0; i < stazioni[TS_PRIMI].num_piatti; i++) {
        int avanzati = stazioni[TS_PRIMI].quant[i];
        if(avanzati > 0) {
            stat.num_primi_piatti_avanzati_tot += avanzati;
            stat.num_primi_piatti_avanzati_day += avanzati;
            stat.num_piatti_avanzati_tot += avanzati;
            stat.num_piatti_avanzati_day += avanzati;
        }
    }
    
    // SECONDI
    for(int i = 0; i < stazioni[TS_SECONDI].num_piatti; i++) {
        int avanzati = stazioni[TS_SECONDI].quant[i];
        if(avanzati > 0) {
            stat.num_secondi_piatti_avanzati_tot += avanzati;
            stat.num_secondi_piatti_avanzati_day += avanzati;
            stat.num_piatti_avanzati_tot += avanzati;
            stat.num_piatti_avanzati_day += avanzati;
        }
    }
    
    if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere le statistiche!");
        return 0;
    }
    
    return 1;
}

int resetta_semafori(void) {
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        int num_sem = 0;

        switch(s) {
            case TS_PRIMI:
                num_sem = NOF_WK_SEATS_PRIMI;
                break;
            case TS_SECONDI:
                num_sem = NOF_WK_SEATS_SECONDI;
                break;
            case TS_DESSERT:
                num_sem = NOF_WK_SEATS_COFFEE;
                break;
            case TS_CASSA:
                num_sem = NOF_WK_SEATS_CASSA;
                break;
            default:
                break;
        }

        switch(sem_set_all(id_sem_seats_operatori[s], num_sem, 1)) {
            case SEM_SUCCESS:
                break;
            case SEM_RANGE_ERR:
                LOG_ERROR("RESPONSABILE MENSA", "Numero di posti di lavoro alla stazione %s troppo elevato!", STAZIONE_TO_STR(s));
                return 0;
            default:
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti di lavoro (stazione %s)!", STAZIONE_TO_STR(s));
                return 0;
        }

        switch(sem_set_all(id_sem_srvc_utenti[s], num_sem, 0)) {
            case SEM_SUCCESS:
                break;
            case SEM_RANGE_ERR:
                LOG_ERROR("RESPONSABILE MENSA", "Numero di posti di servizio alla stazione %s troppo elevato!", STAZIONE_TO_STR(s));
                return 0;
            default:
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti di servizio (stazione %s)!", STAZIONE_TO_STR(s));
                return 0;
        }
    }

    switch(sem_set_all(id_sem_table_seats, NOF_TABLE_SEATS, 1)) {
        case SEM_SUCCESS:
            break;
        case SEM_RANGE_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Numero di posti delle stazioni di refezione troppo elevato!");
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti stazioni di refezione!");
            return 0;
    }

    return 1;
}

// Funzione che simula il passare del tempo della simulazione
int simulazione_mensa(void) {
    SimClock clock = {.clock = 0, .day = 1, .ns_in_min = N_NANO_SECS};

    do {
        if(compare_clock_time(&clock, 0, 0) == 0) {
            LOG_RSP("(%02d:%02d) Inizio del giorno %d!", get_clock_hours(&clock), get_clock_minutes(&clock), clock.day);

            if(!resetta_semafori()) {
                return 0;
            }
        } else if(compare_clock_time(&clock, 7, 0) == 0) {
            LOG_RSP("(%02d:%02d) Tutti gli OPERATORI si rechino al lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock));
            
            if(shmem_write(&(int){SSTATUS_START_DAY}, 1, sizeof(int), &shmem_sstatus) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria dello stato della simulazione!");
                return 0;
            }

            kill(-pgid_operatori, SIG_EVENTO_MENSA);
        } else if(compare_clock_time(&clock, 10, 0) == 0) {
            LOG_RSP("(%02d:%02d) Apertura della mensa. Arrivano gli UTENTI!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(shmem_write(&(int){SSTATUS_OPEN}, 1, sizeof(int), &shmem_sstatus) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria dello stato della simulazione!");
                return 0;
            }

            kill(-pgid_operatori, SIG_EVENTO_MENSA);
            kill(-pgid_utenti, SIG_EVENTO_MENSA);
        }

        if(in_range_clock_time(&clock, 10, 9, 50, 20, 20)) {
            if(!refill_stazioni_primi_secondi(&clock)) {
                return 0;
            }
        }

        /*if(compare_clock_time(&clock, 20, 30) == 0) {
            LOG_RSP("(%02d:%02d) Chiusura della mensa. Tutti gli OPERATORI lascino le postazioni!", get_clock_hours(&clock), get_clock_minutes(&clock));
            shmem_write(&(int){SSTATUS_END_DAY}, 1, sizeof(int), &shmem_sstatus);
            kill(-pgid_operatori, SIG_EVENTO_MENSA);
            kill(-pgid_utenti, SIG_EVENTO_MENSA);
        }*/

        if(compare_clock_time(&clock, 20, 30) == 0) {
            LOG_RSP("(%02d:%02d) Chiusura della mensa. Tutti gli OPERATORI lascino le postazioni!", get_clock_hours(&clock), get_clock_minutes(&clock));
            
            // Conta i piatti avanzati prima della fine giornata
            if(!conta_piatti_avanzati()) {
                exit(EXIT_FAILURE);
            }

            
            //----- GESTIONE OVERLOAD -----
            int utenti_in_attesa = 0;

            // Controllo delle code
            // if forse da implementare in message_queue.c
            for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++){
                struct msqid_ds coda;
                if(msgctl(id_mqueue_utenti[s], IPC_STAT, &coda) == -1){
                    LOG_ERROR("RESPONSABILE MENSA", "Impossibile controllare la coda messaggi degli UTENTI (stazione %s)!", STAZIONE_TO_STR(s));
                    exit(EXIT_FAILURE);
                }
                utenti_in_attesa += coda.msg_qnum;
            }
            
            LOG_RSP("Utenti in attesa: %d", utenti_in_attesa);

            // Controllo della condizione di overload
            if(utenti_in_attesa > OVERLOAD_THRESHOLD) {
                LOG_RSP("--- TERMINAZIONE PER OVERLOAD ---");
                LOG_RSP("Numero utenti in attesa (%d) > soglia (%d)", utenti_in_attesa, OVERLOAD_THRESHOLD);
                
                shmem_write(&(int){SSTATUS_END_SIM}, 1, sizeof(int), &shmem_sstatus);
                kill(-pgid_operatori, SIG_EVENTO_MENSA);
                kill(-pgid_utenti, SIG_EVENTO_MENSA);

                sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS);
                sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS);
                
                sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM);
                LOG_RSP("Tutti gli OPERATORI sono stati terminati!");
                
                kill(-pgid_utenti, SIG_EVENTO_MENSA);
                sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM);
                LOG_RSP("Tutti gli UTENTI sono stati terminati!");
                
                //ci sono già fuori dalla funzione simulazione_mensa
                // Stampa statistiche finali
                /*Statistiche stat_finale;
                if(shmem_read(&stat_finale, 1, sizeof(Statistiche), &shmem_stat) == SHM_SUCCESS) {
                    stampa_statistiche_finali(&stat_finale, clock.day);
                    salva_statistiche_finali_txt("output/statistiche.txt", &stat_finale, clock.day);
                    salva_statistiche_finali_csv("output/statistiche_finali.csv", &stat_finale, clock.day);
                }*/
                
                return 0;
            }

            // aggiungere controllo errore
            shmem_write(&(int){SSTATUS_END_DAY}, 1, sizeof(int), &shmem_sstatus);
            kill(-pgid_operatori, SIG_EVENTO_MENSA);
            kill(-pgid_utenti, SIG_EVENTO_MENSA);
            
            // Leggi e stampa statistiche giornaliere
            Statistiche stat_day;
            if(shmem_read(&stat_day, 1, sizeof(Statistiche), &shmem_stat) == SHM_SUCCESS) {
                stampa_statistiche_giornaliere(&stat_day, clock.day);
                salva_statistiche_giornaliere_txt("output/statistiche.txt", &stat_day, clock.day);
                salva_statistiche_giornaliere_csv("output/statistiche_giornaliere.csv", &stat_day, clock.day);
                
                // Azzera statistiche giornaliere per il giorno successivo
                azzeramento_statistiche_giornaliere(&stat_day);
                shmem_write(&stat_day, 1, sizeof(Statistiche), &shmem_stat);
            }
        }

        step_clock_time(&clock);
    } while(clock.day <= SIM_DURATION);

    //----- GESTIONE TIMEOUT -----
    LOG_RSP("--- TERMINAZIONE PER TIMEOUT ---");
    LOG_RSP("Durata simulazione (%d giorni) > durata massima (%d giorni)", clock.day, SIM_DURATION);

    return 1;
}

// Entry point della simulazione. Alloca operatori, utenti, risorse e gestisce gli errori.
int main(int argc, char *argv[]) {
    // -- DATI DEL MAIN --
    FILE *file_config_dati = NULL;
    FILE *file_menu = NULL;

    semerr_t sem_err;

    // -- INIZIALIZZAZIONI PRELIMINARI --
    atexit(free_all_resources);

    handle_signal(SIGINT, signal_handler);
    handle_signal(SIGTERM, signal_handler);
    handle_signal(SIGTSTP, signal_handler);
    handle_signal(SIGQUIT, signal_handler);
    handle_signal(SIGHUP, signal_handler);
    handle_signal(SIGSEGV, signal_handler);
    handle_signal(SIGBUS, signal_handler);
    handle_signal(SIGABRT, signal_handler);
    handle_signal(SIG_FIGLIO_INT, signal_handler);
    handle_signal(SIGPIPE, SIG_IGN);

    srand(time(NULL) ^ getpid());

    // -- CONTROLLI/RICEZIONE ARGOMENTI RIGA DI COMANDO --
    if(argc != ARG_COUNT_RESPONSABILE_MENSA) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <file_parametri> <file_menu>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

    // -- LETTURA DEI FILE --
    // Lettura del file di configurazione
    if(!apertura_file(&file_config_dati, argv[2], "rt")) {
        exit(EXIT_FAILURE);
    }
    if(!recupero_dati(file_config_dati)) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_config_dati)) {
        exit(EXIT_FAILURE);
    }
    if(!controllo_parametri()) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP("File di configurazione aperto e parametri caricati correttamente!");

    // Lettura del menu
    if(!apertura_file(&file_menu, argv[3], "rt")) {
        exit(EXIT_FAILURE);
    }
    if(!leggi_menu(file_menu)) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_menu)) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP("File contenente il menu aperto e caricato correttamente!");

    // Lettura delle statistiche
    // ...

    // -- INIZIALIZZAZIONE RISORSE --
    // Inizializzazione delle risorse IPC
    if(!inizializza_risorse_ipc()) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP("Tutte le risorse IPC sono state inizializzate!");

    // -- CREAZIONE DEI PROCESSI --
    // Creazione dei processi di tipo operatore
    if(!inizializza_operatori()) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli operatori siano stati inizializzati
    sem_err = sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM);
    if(sem_err == SEM_TIMEOUT_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tuti gli OPERATORI, timeout raggiunto!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }
    LOG_RSP("Tutti gli OPERATORI sono stati inizializzati correttamente!");

    // Creazione dei processi di tipo utente
    if(!inizializza_utenti()) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli utenti siano stati inizializzati
    sem_err = sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM);
    if(sem_err == SEM_TIMEOUT_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli UTENTI, timeout raggiunto!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo UTENTI!");
        exit(EXIT_FAILURE);
    }
    LOG_RSP("Tutti gli UTENTI sono stati inizializzati correttamente!");

    // -- INIZIO SIMULAZIONE --
    kill(-pgid_operatori, SIGCONT);
    kill(-pgid_utenti, SIGCONT);

    LOG_RSP("Inizio simulazione!");
    inizializza_file_output("output/statistiche.txt");
    inizializza_file_output_csv("output/statistiche_giornaliere.csv");
    
    simulazione_mensa();
        
    // Stampa statistiche finali
    Statistiche stat_finale;
    if(shmem_read(&stat_finale, 1, sizeof(Statistiche), &shmem_stat) == SHM_SUCCESS) {
        stampa_statistiche_finali(&stat_finale, SIM_DURATION);
        salva_statistiche_finali_txt("output/statistiche.txt", &stat_finale, SIM_DURATION);
        salva_statistiche_finali_csv("output/statistiche_finali.csv", &stat_finale, SIM_DURATION);
    }

    // -- FINE SIMULAZIONE --
    LOG_RSP("Fine simulazione!");

    sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS);
    sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS);

    shmem_write(&(int){SSTATUS_END_SIM}, 1, sizeof(int), &shmem_sstatus);
    kill(-pgid_operatori, SIG_EVENTO_MENSA);

    sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM);
    LOG_RSP("Tutti gli OPERATORI sono stati terminati!");

    kill(-pgid_utenti, SIG_EVENTO_MENSA);

    sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM);
    LOG_RSP("Tutti gli UTENTI sono stati terminati!");

    return EXIT_SUCCESS;
}
