#include <math.h>
#include <time.h>

#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>


// --- COSTANTI ---
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 22
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS NUM_STAZIONI_DISTRIBUZIONE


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
Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE] = {
    {.id_sem_wk_seats = -1, .id_mqueue_utenti = -1},
    {.id_sem_wk_seats = -1, .id_mqueue_utenti = -1},
    {.id_sem_wk_seats = -1, .id_mqueue_utenti = -1},
    {.id_sem_wk_seats = -1, .id_mqueue_utenti = -1}
};

// Process group id dei processi figli
pid_t pgid_operatori = 0;
pid_t pgid_utenti = 0;


// --- RISORSE IPC ---
// Path del file per la generazione della chiave
char *ftok_file_path = NULL;

// Id dei semafori
int id_sem_ctrl_operatori = -1; // Controllo su inizializzazione e terminazione
int id_sem_ctrl_utenti = -1;    // Controllo su inizializzazione e terminazione

// Segmenti di memoria condivisa
shmem_seg shmem_stat = {-1, (void *)-1, 0, -1};
shmem_seg shmem_stazioni = {-1, (void *)-1, 0, -1};
shmem_seg shmem_sstatus = {-1, (void *)-1, 0, -1};


// --- FUNZIONI ---
// Funzione che intercetta i segnali
void handle_signal(int sig) {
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
// p_count è necessario per contare quanti parametri sono stati settati,
// per controllo validità.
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
// p_count è necessario per contare quanti parametri sono stati settati,
// per controllo validità.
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
        if(equals(parameter, "SIM_DURATION")) {
            if(!set_parametro_int(&SIM_DURATION, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "N_NANO_SECS")) {
            if(!set_parametro_int(&N_NANO_SECS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "OVERLOAD_THRESHOLD")) {
            if(!set_parametro_int(&OVERLOAD_THRESHOLD, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_WORKERS")) {
            if(!set_parametro_int(&NOF_WORKERS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_USERS")) {
            if(!set_parametro_int(&NOF_USERS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_PRIMI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_SECONDI")) {
            if(!set_parametro_int(&NOF_WK_SEATS_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_COFFEE")) {
            if(!set_parametro_int(&NOF_WK_SEATS_COFFEE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_CASSA")) {
            if(!set_parametro_int(&NOF_WK_SEATS_CASSA, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_TABLE_SEATS")) {
            if(!set_parametro_int(&NOF_TABLE_SEATS, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "NOF_PAUSE")) {
            if(!set_parametro_int(&NOF_PAUSE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "AVG_SRVC_PRIMI")) {
            if(!set_parametro_int(&AVG_SRVC_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "AVG_SRVC_SECONDI")) {
            if(!set_parametro_int(&AVG_SRVC_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "AVG_SRVC_COFFEE")) {
            if(!set_parametro_int(&AVG_SRVC_COFFEE, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "AVG_SRVC_CASSA")) {
            if(!set_parametro_int(&AVG_SRVC_CASSA, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "AVG_REFILL_PRIMI")) {
            if(!set_parametro_int(&AVG_REFILL_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "MAX_PORZIONI_PRIMI")) {
            if(!set_parametro_int(&MAX_PORZIONI_PRIMI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "AVG_REFILL_SECONDI")) {
            if(!set_parametro_int(&AVG_REFILL_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "MAX_PORZIONI_SECONDI")) {
            if(!set_parametro_int(&MAX_PORZIONI_SECONDI, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "PRICE_PRIMI")) {
            if(!set_parametro_double(&PRICE_PRIMI, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "PRICE_SECONDI")) {
            if(!set_parametro_double(&PRICE_SECONDI, value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(equals(parameter, "PRICE_COFFEE")) {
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
    if(N_NANO_SECS <= 0) {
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
    if(AVG_REFILL_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore rifornimento periodico primi non valido!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero SECONDI
    if(MAX_PORZIONI_SECONDI < 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore massimo rifornimento giornaliero secondi insufficiente!");
        return 0;
    }
    if(AVG_REFILL_SECONDI <= 0) {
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
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci, 3: caffè
    int categoria_corrente = -1;

    stazioni[PRIMI].num_piatti = 0;
    stazioni[SECONDI].num_piatti = 0;
    stazioni[DESSERT].num_dolci = 0;
    stazioni[DESSERT].num_caffe = 0;

    while(fgets(line, MAX_LINE_LEN, file_menu)) {
        // Rimozione \n alla fine della linea
        size_t line_len = strlen(line);
        if(line[line_len - 1] == '\n') {
            line[line_len - 1] = '\0';
        }

        // Linea vuota
        if(equals(line, "")) {
            continue;
        }

        // Filtro gli header e i piatti nel menu
        if(line[0] == '-') {
            // Verifica ordine corretto della tipologia dei piatti
            if(equals(line, "- PRIMI -")) {
                if(categoria_corrente != -1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria primi duplicata o in posizione errata!");
                    return 0;
                }

                categoria_corrente = 0;
            } else if(equals(line, "- SECONDI -")) {
                if(categoria_corrente != 0) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria secondi duplicata, in posizione errata o categoria primi mancante!");
                    return 0;
                }

                categoria_corrente = 1;
            } else if(equals(line, "- DOLCI -")) {
                if(categoria_corrente != 1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria dolci duplicata, in posizione errata o categoria secondi mancante!");
                    return 0;
                }

                categoria_corrente = 2;
            } else if(equals(line, "- CAFFE' -")) {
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
                    if(stazioni[PRIMI].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di primi raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[PRIMI].piatti[stazioni[PRIMI].num_piatti], line);
                    stazioni[PRIMI].quant[stazioni[PRIMI].num_piatti] = 0;
                    stazioni[PRIMI].num_piatti++;
                    break;

                case 1:
                    if(stazioni[SECONDI].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di secondi raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[SECONDI].piatti[stazioni[SECONDI].num_piatti], line);
                    stazioni[SECONDI].quant[stazioni[SECONDI].num_piatti] = 0;
                    stazioni[SECONDI].num_piatti++;
                    break;

                case 2:
                    if(stazioni[DESSERT].num_dolci >= MAX_DOLCI) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di dolci raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[DESSERT].dolci[stazioni[DESSERT].num_dolci], line);
                    stazioni[DESSERT].quant_dolci[stazioni[DESSERT].num_dolci] = -1;
                    stazioni[DESSERT].num_dolci++;
                    break;

                case 3:
                    if(stazioni[DESSERT].num_caffe >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di caffe' raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[DESSERT].caffe[stazioni[DESSERT].num_caffe], line);
                    stazioni[DESSERT].quant_caffe[stazioni[DESSERT].num_caffe] = -1;
                    stazioni[DESSERT].num_caffe++;
                    break;

                // Piatti senza categoria
                default:
                    LOG_ERROR("RESPONSABILE MENSA", "Individuati dei piatti non categorizzati!");
                    return 0;
            }
        }
    }

    // Controllo numero di categorie esatte
    if(categoria_corrente != 3) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di categorie errato!");
        return 0;
    }

    // Controllo numero minimo di piatti per categoria
    if(stazioni[PRIMI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero primi insufficiente!");
        return 0;
    }
    if(stazioni[SECONDI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero secondi insufficiente!");
        return 0;
    }
    if(stazioni[DESSERT].num_dolci < MIN_DISHES_DESSERT) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero dolci insufficiente!");
        return 0;
    }
    if(stazioni[DESSERT].num_caffe < MIN_DISHES_DESSERT) {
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

// Crea i processi di tipo operatore e gli assegna in base alla priorità delle stazioni di distribuzione
int inizializza_operatori() {
    // Array contenente le tipologie delle stazioni insieme alla priorità
    int avg_srvc_array[NUM_STAZIONI_DISTRIBUZIONE] = {
        AVG_SRVC_PRIMI,
        AVG_SRVC_SECONDI,
        AVG_SRVC_COFFEE,
        AVG_SRVC_CASSA
    };

    int operatori_restanti = NOF_WORKERS - MIN_NOF_WORKERS;
    int avg_srvc_tot = AVG_SRVC_PRIMI + AVG_SRVC_SECONDI + AVG_SRVC_COFFEE + AVG_SRVC_CASSA;

    // Assegna gli operatori in base alla priorità, tramite proporzione:
    // avg_srvc_tot : AVG_SRVC_* = operatori_restanti : x ---> x = (AVG_SRVC_* x operatori_restanti) / avg_srvc_tot
    for(int k = 0; k < MIN_NOF_WORKERS * 2; k++) {
        int soglia = 1;

        // Controllo se il numero di operatori minimo è già stato assegnato
        if(k >= MIN_NOF_WORKERS) {
            soglia = round((avg_srvc_array[k % NUM_STAZIONI_DISTRIBUZIONE] * operatori_restanti) / (float)avg_srvc_tot);
        }

        for(int j = 0; j < soglia; j++) {
            char tipologia_stazione[MAX_LINE_LEN];
            snprintf(tipologia_stazione, MAX_LINE_LEN, "%d", (TipoStazione)(k % NUM_STAZIONI_DISTRIBUZIONE));

            char *argv_operatore[ARG_COUNT_OPERATORE + 1] = {
                "operatore",
                ftok_file_path,
                tipologia_stazione,
                NULL
            };

            sperr_t err = crea_sub_processo("./bin/operatore", argv_operatore, &pgid_operatori);
            if(err == SP_EXECVE_ERR) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare OPERATORE!");
                return 0;
            } else if(err != SP_SUCCESS) {
                return 0;
            }
        }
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

        sperr_t err = crea_sub_processo("./bin/utente", argv_utente, &pgid_utenti);
        if(err == SP_EXECVE_ERR) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare UTENTE!");
            return 0;
        } else if(err != SP_SUCCESS) {
            return 0;
        }
    }

    return 1;
}

// Inizializza una giornata della simulazione
int refill_stazioni_primi_secondi(void) {
    for(int k = 0; k < stazioni[PRIMI].num_piatti; k++) {
        stazioni[PRIMI].quant[k] = genera_valore_intervallo(AVG_REFILL_PRIMI, 20);
    }
    for(int k = 0; k < stazioni[SECONDI].num_piatti; k++) {
        stazioni[SECONDI].quant[k] = genera_valore_intervallo(AVG_REFILL_SECONDI, 20);
    }

    shmem_write(stazioni, 4, sizeof(Stazione), &shmem_stazioni);

    return 1;
}

int inizializza_memoria_stazioni(void) {
    stazioni[PRIMI].tipo = PRIMI;
    stazioni[PRIMI].tempo_medio_servizio = AVG_SRVC_PRIMI;
    stazioni[PRIMI].posti_lavoro_totali = NOF_WK_SEATS_PRIMI;
    stazioni[PRIMI].max_porzioni = MAX_PORZIONI_PRIMI;

    stazioni[SECONDI].tipo = SECONDI;
    stazioni[SECONDI].tempo_medio_servizio = AVG_SRVC_SECONDI;
    stazioni[SECONDI].posti_lavoro_totali = NOF_WK_SEATS_SECONDI;
    stazioni[SECONDI].max_porzioni = MAX_PORZIONI_SECONDI;

    stazioni[DESSERT].tipo = DESSERT;
    stazioni[DESSERT].tempo_medio_servizio = AVG_SRVC_COFFEE;
    stazioni[DESSERT].posti_lavoro_totali = NOF_WK_SEATS_COFFEE;
    stazioni[DESSERT].max_porzioni = -1;

    stazioni[CASSA].tipo = CASSA;
    stazioni[CASSA].tempo_medio_servizio = AVG_SRVC_CASSA;
    stazioni[CASSA].posti_lavoro_totali = NOF_WK_SEATS_CASSA;
    stazioni[CASSA].prezzo_primi = PRICE_PRIMI;
    stazioni[CASSA].prezzo_secondi = PRICE_SECONDI;
    stazioni[CASSA].prezzo_dessert = PRICE_COFFEE;

    return 1;
}

// Inizializza tutte le risorse IPC necessarie (semafori, code di messaggi, segmenti di memoria condivisa)
int inizializza_risorse_ipc(void) {
    semerr_t sem_err;

    // -- CODE DI MESSAGGI --
    stazioni[PRIMI].id_mqueue_utenti = mqueue_create(ftok_file_path, ID_MQUEUE_UTENTI_PRIMI);
    if(stazioni[PRIMI].id_mqueue_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare coda messaggi UTENTI (stazione PRIMI)!");
        return 0;
    }

    // -- SEMAFORI --
    // Creazione e inizializzazione del semaforo controllo operatori
    id_sem_ctrl_operatori = sem_create(1, ftok_file_path, ID_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo OPERATORI!");
        return 0;
    }
    sem_err = sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di OPERATORI troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo OPERATORI!");
        return 0;
    }

    // Creazione e inizializzazione del semaforo di controllo utenti
    id_sem_ctrl_utenti = sem_create(1, ftok_file_path, ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo UTENTI!");
        return 0;
    }
    sem_err = sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di UTENTI troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo UTENTI!");
        return 0;
    }

    // Creazione e inizializzazione dei semaforo controllo postazioni stazione PRIMI
    stazioni[PRIMI].id_sem_wk_seats = sem_create(NOF_WK_SEATS_PRIMI, ftok_file_path, ID_SEM_WK_SEATS_PRIMI);
    if(stazioni[PRIMI].id_sem_wk_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo posti di lavoro (stazione PRIMI)!");
        return 0;
    }
    sem_err = sem_set_all(stazioni[PRIMI].id_sem_wk_seats, NOF_WK_SEATS_PRIMI, 1);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti di lavoro alla stazione PRIMI troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti di lavoro (stazione PRIMI)!");
        return 0;
    }

    // Creazione e inizializzazione dei semaforo controllo postazioni stazione SECONDI
    stazioni[SECONDI].id_sem_wk_seats = sem_create(NOF_WK_SEATS_SECONDI, ftok_file_path, ID_SEM_WK_SEATS_SECONDI);
    if(stazioni[SECONDI].id_sem_wk_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo posti di lavoro (stazione SECONDI)!");
        return 0;
    }
    sem_err = sem_set_all(stazioni[SECONDI].id_sem_wk_seats, NOF_WK_SEATS_SECONDI, 1);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posto di lavoro alla stazione SECONDI troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti di lavoro (stazione SECONDI)!");
        return 0;
    }

    // Creazione e inizializzazione dei semaforo controllo postazioni stazione DESSERT
    stazioni[DESSERT].id_sem_wk_seats = sem_create(NOF_WK_SEATS_COFFEE, ftok_file_path, ID_SEM_WK_SEATS_DESSERT);
    if(stazioni[DESSERT].id_sem_wk_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo posti di lavoro (stazione DESSERT)!");
        return 0;
    }
    sem_err = sem_set_all(stazioni[DESSERT].id_sem_wk_seats, NOF_WK_SEATS_COFFEE, 1);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti di lavoro alla stazione DESSERT troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti di lavoro (stazione DESSERT)!");
        return 0;
    }

    // Creazione e inizializzazione dei semaforo controllo postazioni stazione CASSA
    stazioni[CASSA].id_sem_wk_seats = sem_create(NOF_WK_SEATS_CASSA, ftok_file_path, ID_SEM_WK_SEATS_CASSA);
    if(stazioni[CASSA].id_sem_wk_seats == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo posti di lavoro (stazione CASSA)!");
        return 0;
    }
    sem_err = sem_set_all(stazioni[CASSA].id_sem_wk_seats, NOF_WK_SEATS_CASSA, 1);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti di lavoro alla stazione CASSA troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare valore semaforo controllo posti di lavoro (stazione CASSA)!");
        return 0;
    }

    // -- SEGMENTI DI MEMORIA CONDIVISA --
    // Creazione del segmento di memoria per le statistiche
    if(shmem_create(1, sizeof(Statistiche), ftok_file_path, ID_SHMEM_STAT, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare il segmento di memoria delle statistiche!");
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
    if(shmem_write(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nel segmento di memoria delle stazioni!");
        return 0;
    }

    return 1;
}

// Funzione che libera tutte le risorse: heap, IPC, file, ...
void free_all_resources(void) {
    for(TipoStazione k = PRIMI; k <= CASSA; k++) {
        if(stazioni[k].id_mqueue_utenti != -1) {
            if(!mqueue_destroy(stazioni[k].id_mqueue_utenti)) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere la coda messaggi degli utenti (stazione %s)!", STAZIONE_TO_STR(k));
            } 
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

    for(TipoStazione k = PRIMI; k <= CASSA; k++) {
        if(stazioni[k].id_sem_wk_seats != -1) {
            if(sem_destroy(stazioni[k].id_sem_wk_seats) != SEM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo posti di lavoro (stazione %s)!", STAZIONE_TO_STR(k));
            }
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

    LOG_RSP("Tutte le risorse IPC sono state distrutte!");
}

// Funzione che simula il passare del tempo della simulazione
void simulazione_mensa(void) {
    struct timespec delay = {
        .tv_sec  = N_NANO_SECS / 1e9,
        .tv_nsec = N_NANO_SECS % (long)1e9
    };
    int clock = 0;
    int day = 1;

    do {
        if(clock == 0) {
            LOG_RSP("(%02d:%02d) Nuovo giorno!", clock / 60, clock % 60);
        }

        if(clock / 60 == 7 && clock % 60 == 0) {
            LOG_RSP("(%02d:%02d) Tutti gli OPERATORI si rechino al lavoro!", clock / 60, clock % 60);
            shmem_write(&(int){SSTATUS_START_DAY}, 1, sizeof(int), &shmem_sstatus);
            kill(-pgid_operatori, SIG_EVENTO_MENSA);
        }

        if(clock / 60 == 10 && clock % 60 == 0) {
            LOG_RSP("(%02d:%02d) Apertura della mensa. Arrivano gli UTENTI!", clock / 60, clock % 60);
            shmem_write(&(int){SSTATUS_OPEN}, 1, sizeof(int), &shmem_sstatus);
            kill(-pgid_operatori, SIG_EVENTO_MENSA);
            kill(-pgid_utenti, SIG_EVENTO_MENSA);
        }

        if(clock / 60 >= 10 && clock / 60 < 15 && clock % 10 == 0) {
            refill_stazioni_primi_secondi();
            //LOG_RSP("(%02d:%02d) Effettuato refill nelle stazioni PRIMI e SECONDI!" , clock / 60, clock % 60);
        }

        if(clock / 60 == 15 && clock % 60 == 0) {
            LOG_RSP("(%02d:%02d) Chiusura della mensa. Gli UTENTI vanno via!", clock / 60, clock % 60);
            shmem_write(&(int){SSTATUS_CLOSE}, 1, sizeof(int), &shmem_sstatus);
            kill(-pgid_operatori, SIG_EVENTO_MENSA);
            kill(-pgid_utenti, SIG_EVENTO_MENSA);
        }

        if(clock / 60 == 18 && clock % 60 == 0) {
            LOG_RSP("(%02d:%02d) Tutti gli OPERATORI lascino le postazioni!", clock / 60, clock % 60);
            shmem_write(&(int){SSTATUS_END_DAY}, 1, sizeof(int), &shmem_sstatus);
            kill(-pgid_operatori, SIG_EVENTO_MENSA);
        }

        clock++;

        if(clock / 60 >= 24) {
            day++;
            clock = 0;
        }

        nanosleep(&delay, NULL);
    } while(day <= SIM_DURATION);
}

// Entry point della simulazione. Alloca operatori, utenti, risorse e gestisce gli errori.
int main(int argc, char *argv[]) {
    // -- DATI DEL MAIN --
    FILE *file_config_dati = NULL;
    FILE *file_menu = NULL;

    semerr_t sem_err;


    // -- INIZIALIZZAZIONI PRELIMINARI --
    atexit(free_all_resources);

    struct sigaction sa;

    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGTSTP, &sa, NULL);
    sigaction(SIGQUIT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIG_FIGLIO_INT, &sa, NULL);

    sa.sa_handler = SIG_IGN;
    sigaction(SIGPIPE, &sa, NULL);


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
    inizializza_memoria_stazioni();
    LOG_RSP("Tutte le stazioni sono state inizializzate!");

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

    simulazione_mensa();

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
