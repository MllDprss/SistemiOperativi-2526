#include <math.h>

#include <utility.h>

// --- COSTANTI ---
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 22
// Numero di stazioni di distribuzione
#define NUM_STAZIONI_DISTRIBUZIONE 4
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS NUM_STAZIONI_DISTRIBUZIONE
// Numero massimo di piatti per tipologia nel menu
#define MAX_DISHES 16
// Numero minimo di piatti per PRIMI-SECONDI
#define MIN_DISHES_PRIMI_SECONDI 2
// Numero minimo di piatti per DOLCI-CAFFE
#define MIN_DISHES_DOLCI_CAFFE 1

// -- STRUCT --
// Struct per categoria dei piatti
typedef struct {
    char piatti[MAX_DISHES][MAX_LINE_LEN]; // Elenco di piatti per categoria
    int quant[MAX_DISHES];                 // Quantità disponibile per ogni piatto
    int num;                               // Dimensione array elenco di piatti
} Categoria;

// Struct per il menù
typedef struct {
    Categoria primi;
    Categoria secondi;
    Categoria dolci;
    Categoria caffe;
} Menu;

// Enum usata per gli errori di crea_sub_processo
typedef enum {
    SP_SUCCESS = 0,
    SP_FORK_ERR,
    SP_EXECVE_ERR
} sperr_t;

// --- PARAMETRI ---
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

// --- RISORSE IPC ---
// Path del file per la generazione della chiave
char *ftok_file_path;

// Id dei semafori
int id_sem_ctrl_operatori = -1; // Controlla che tutti gli operatori siano stati inizializzati
int id_sem_ctrl_utenti = -1; // Controlla che tutti gli utenti siano stati inizializzati
int id_sem_wk_seats_primi = -1;
int id_sem_wk_seats_secondi = -1;
int id_sem_wk_seats_coffe = -1;
int id_sem_wk_seats_cassa = -1;

// Segmenti di memoria condivisa
shmem_seg shmem_stat = {-1, (void *)-1, 0, -1};
shmem_seg shmem_menu = {-1, (void *)-1, 0, -1};;

// --- FUNZIONI ---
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
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione dolci-caffe' insufficiente!");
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
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in minuti, tempo medio erogazione dolci-caffe' insufficiente!");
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
    if(AVG_REFILL_PRIMI <= 0 || AVG_REFILL_PRIMI > MAX_PORZIONI_PRIMI) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore rifornimento periodico primi non valido!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero SECONDI
    if(MAX_PORZIONI_SECONDI < 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore massimo rifornimento giornaliero secondi insufficiente!");
        return 0;
    }
    if(AVG_REFILL_SECONDI <= 0 || AVG_REFILL_SECONDI > MAX_PORZIONI_SECONDI) {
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
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo dolci-caffe' insufficiente!");
        return 0;
    }

    return 1;
}

// Legge il file menu.txt (argv[2]) e popola la struct Menu
int leggi_menu(FILE *file_menu, Menu *menu) {
    char line[MAX_LINE_LEN];
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci, 3: caffè
    int categoria_corrente = -1;

    menu->primi.num = 0;
    menu->secondi.num = 0;
    menu->dolci.num = 0;
    menu->caffe.num = 0;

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
                    if(menu->primi.num >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di primi raggiunto!");
                        return 0;
                    }

                    strcpy(menu->primi.piatti[menu->primi.num], line);
                    menu->primi.quant[menu->primi.num] = 0;
                    menu->primi.num++;
                    break;

                case 1:
                    if(menu->secondi.num >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di secondi raggiunto!");
                        return 0;
                    }

                    strcpy(menu->secondi.piatti[menu->secondi.num], line);
                    menu->secondi.quant[menu->secondi.num] = 0;
                    menu->secondi.num++;
                    break;

                case 2:
                    if(menu->dolci.num >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di dolci raggiunto!");
                        return 0;
                    }

                    strcpy(menu->dolci.piatti[menu->dolci.num], line);
                    menu->dolci.quant[menu->dolci.num] = -1;
                    menu->dolci.num++;
                    break;

                case 3:
                    if(menu->caffe.num >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di caffe' raggiunto!");
                        return 0;
                    }

                    strcpy(menu->caffe.piatti[menu->caffe.num], line);
                    menu->caffe.quant[menu->caffe.num] = -1;
                    menu->caffe.num++;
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
    if(menu->primi.num < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero primi insufficiente!");
        return 0;
    }
    if(menu->secondi.num < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero secondi insufficiente!");
        return 0;
    }
    if(menu->dolci.num < MIN_DISHES_DOLCI_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero dolci insufficiente!");
        return 0;
    }
    if(menu->caffe.num < MIN_DISHES_DOLCI_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero caffe' insufficiente!");
        return 0;
    }

    return 1;
}

// Effettua una fork() su operatore mensa e esegue, il processo specificato, con execve
sperr_t crea_sub_processo(const char *process, char *const *argv) {
    pid_t pid = fork();
    switch(pid) {
        case -1:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile forkare il processo responsabile mensa!");
            return SP_FORK_ERR;

        case 0:
            execve(process, argv, NULL);
            return SP_EXECVE_ERR;

        default:
            waitpid(pid, NULL, WUNTRACED);
    }

    return SP_SUCCESS;
}

// Crea i processi di tipo operatore e gli assegna in base alla priorità delle stazioni di distribuzione
int inizializza_operatori(void) {
    // Array contenente le tipologie delle stazioni insieme alla priorità
    int avg_srvc_array[NUM_STAZIONI_DISTRIBUZIONE] = {
        AVG_SRVC_PRIMI,
        AVG_SRVC_SECONDI,
        AVG_SRVC_COFFEE,
        AVG_SRVC_CASSA
    };
    char *tipologie_stazioni[NUM_STAZIONI_DISTRIBUZIONE] = {
        "PRIMI",
        "SECONDI",
        "COFFEE",
        "CASSA"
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
            char *argv_operatore[ARG_COUNT_OPERATORE + 1] = {
                "operatore",
                ftok_file_path,
                tipologie_stazioni[k % NUM_STAZIONI_DISTRIBUZIONE],
                NULL
            };

            sperr_t err = crea_sub_processo("./bin/operatore", argv_operatore);
            if(err == SP_EXECVE_ERR) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare operatore!");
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

        sperr_t err = crea_sub_processo("./bin/utente", argv_utente);
        if(err == SP_EXECVE_ERR) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare utente numero %d!", k + 1);
            return 0;
        } else if(err != SP_SUCCESS) {
            return 0;
        }
    }

    return 1;
}

// Inizializza una giornata della simulazione
int inizializza_giornata(Menu *menu) {
    for(int k = 0; k < menu->primi.num; k++) {
        menu->primi.quant[k] = AVG_REFILL_PRIMI; // genera_in_intervallo(AVG_REFILL_PRIMI, 20);
    }
    for(int k = 0; k < menu->secondi.num; k++) {
        menu->secondi.quant[k] = AVG_REFILL_SECONDI; // genera_in_intervallo(AVG_REFILL_PRIMI, 20);
    }

    shmem_write(menu, 1, sizeof(Menu), &shmem_menu);

    return 1;
}

// Inizializza tutte le risorse IPC necessarie (semafori, code di messaggi, segmenti di memoria condivisa)
int inizializza_risorse_ipc(void) {
    semerr_t sem_err;

    // -- SEMAFORI --
    // Creazione e inizializzazione del semaforo di controllo operatori
    id_sem_ctrl_operatori = sem_create(1, ftok_file_path, ID_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo di controllo operatori!");
        return 0;
    }
    sem_err = sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di operatori troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo operatori!");
        return 0;
    }

    // Creazione e inizializzazione del semaforo di controllo operatori
    id_sem_ctrl_utenti = sem_create(1, ftok_file_path, ID_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo utenti!");
        return 0;
    }
    sem_err = sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di utenti troppo elevato!");
        return 0;
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo utenti!");
        return 0;
    }

    // Creazione e inizializzazione dei semafori delle postazioni di lavoro
    id_sem_wk_seats_primi = sem_create(NOF_WK_SEATS_PRIMI, ftok_file_path, ID_SEM_WK_SEATS_PRIMI);
    if(id_sem_wk_seats_primi == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo controllo postazioni primi!");
        return 0;
    }
    sem_err = sem_set_all(id_sem_wk_seats_primi, NOF_WK_SEATS_PRIMI, 1);
    if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo controllo postazioni primi!");
        return 0;
    }

    // -- SEGMENTI DI MEMORIA CONDIVISA --
    // Creazione del segmento di memoria per le statistiche
    if(shmem_create(1, sizeof(Statistiche), ftok_file_path, ID_SHMEM_STAT, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare il segmento di memoria delle statistiche!");
        return 0;
    }

    // Creazione del segmento di memoria per il menu
    if(shmem_create(1, sizeof(Menu), ftok_file_path, ID_SHMEM_MENU, &shmem_menu) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare il segmento di memoria del menu!");
        return 0;
    }

    return 1;
}

// Funzione che intercetta i segnali
void handle_signal(int sig) {
    switch(sig) {
        case SIGINT:
            LOG_ERROR("RESPONSABILE MENSA", "Intercettato SIGINT. Rilascio delle risorse IPC!");
            break;

        case SIGTERM:
            LOG_ERROR("RESPONSABILE MENSA", "Intercettato SIGTERM. Rilascio risorse IPC!");
    }

    exit(EXIT_FAILURE);
}

// Funzione che libera tutte le risorse: heap, IPC, file, ...
void free_all_resources(void) {
    if(id_sem_ctrl_operatori != -1) {
        if(!sem_destroy(id_sem_ctrl_operatori)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo di controllo operatori!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Semaforo di controllo operatori distrutto!");
        }
    }

    if(id_sem_ctrl_utenti != -1) {
        if(!sem_destroy(id_sem_ctrl_utenti)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo di controllo utenti!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Semaforo di controllo utenti distrutto!");
        }
    }

    if(id_sem_wk_seats_primi != -1) {
        if(!sem_destroy(id_sem_wk_seats_primi)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo controllo postazioni primi!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Semaforo di controllo postazioni primi distrutto!");
        }
    }

    if(shmem_stat.id != -1) {
        if(shmem_destroy(&shmem_stat) != SHM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il segmento di memoria delle statistiche!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Segmento di memoria delle statistiche distrutto!");
        }
    }

    if(shmem_menu.id!= -1) {
        if(shmem_destroy(&shmem_menu) != SHM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il segmento di memoria del menu!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Segmento di memoria del menu distrutto!");
        }
    }
}

// Entry point della simulazione. Alloca operatori, utenti, risorse e gestisce gli errori.
int main(int argc, char *argv[]) {
    FILE *file_config_dati = NULL;
    FILE *file_menu = NULL;
    Menu menu_del_giorno;

    semerr_t sem_err;

    atexit(free_all_resources);

    signal(SIGSTARTSIM, SIG_IGN);
    signal(SIGCONT, SIG_IGN);
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    if(argc != ARG_COUNT_RESPONSABILE_MENSA) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <file_parametri> <file_menu>", argv[0]);
        exit(EXIT_FAILURE);
    }

    ftok_file_path = argv[1];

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
    LOG_WARNING("RESPONSABILE MENSA", "File di configurazione aperto e parametri caricati correttamente!");

    // Lettura del menu
    if(!apertura_file(&file_menu, argv[3], "rt")) {
        exit(EXIT_FAILURE);
    }
    if(!leggi_menu(file_menu, &menu_del_giorno)) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_menu)) {
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "File contenente il menu aperto e caricato correttamente!");

    // Lettura delle statistiche
    // ...

    // Inizializzazione delle risorse IPC
    if(!inizializza_risorse_ipc()) {
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Tutte le risorse IPC sono state inizializzate!");

    // Creazione dei processi di tipo operatore
    if(!inizializza_operatori()) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli operatori siano stati inizializzati
    sem_err = sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM);
    if(sem_err == SEM_TIMEOUT_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tuti gli operatori, timeout raggiunto!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo operatori!");
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Tutti gli operatori sono stati inizializzati correttamente!");

    // Creazione dei processi di tipo utente
    if(!inizializza_utenti()) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli utenti siano stati inizializzati
    sem_err = sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM);
    if(sem_err == SEM_TIMEOUT_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli utenti, timeout raggiunto!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo utenti!");
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Tutti gli utenti sono stati inizializzati correttamente!");

    kill(0, SIGCONT);

    LOG_WARNING("RESPONSABILE MENSA", "Inizio simulazione!");
    inizializza_giornata(&menu_del_giorno);
    kill(0, SIGSTARTSIM);

    while(1) {}

    return EXIT_SUCCESS;
}
