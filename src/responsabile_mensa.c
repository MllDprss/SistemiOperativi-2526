#include <unistd.h>
#include <sys/wait.h>

#include <utility.h>

// --- COSTANTI ---
// Numero di argomenti previsti
#define ARGC_COUNT 3
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 22
// Numero di stazioni di distribuzione
#define NUM_STAZIONI_DISTRIBUZIONE 4
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS NUM_STAZIONI_DISTRIBUZIONE
// Numero massimo di piatti per tipologia nel menu
#define MAX_DISHES 10

// --- GLOBALS ---
// Struct utilizzata per ordinare per priorità le tipologie di stazioni
typedef struct {
    char *name;
    int priority;
} PriorStazione;
// Array contenente le tipologie delle stazioni insieme alla priorità
PriorStazione tipologie_stazioni[] = {{"PRIMI", -1}, {"SECONDI", -1}, {"COFFEE", -1}, {"CASSA", -1}};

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

// -- RISORSE --
// File di input
FILE *file_config_dati = NULL;
FILE *file_menu = NULL;

// Id dei semafori
int sem_id_operatori = -1;
int sem_id_utenti = -1;

// -- STRUCT --
// Struct per categoria dei piatti
typedef struct {
    char piatti[MAX_DISHES][MAX_LINE_LEN];
    int conteggio;
} Categoria;

// Struct per il menù
typedef struct {
    Categoria primi;
    Categoria secondi;
    Categoria dolci;
} Menu;

// --- FUNZIONI ---
// Apertura del file
ErrorCode apertura_file(FILE **file, char const *name, char *method) {
    *file = fopen(name, method);

    if(!*file) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Errore nell'apertura del file!");
        return FILE_OPEN_ERR;
    }

    return SUCCESS;
}

// Chiusura del file
ErrorCode chiusura_file(FILE *file) {
    if(fclose(file) == EOF) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile chiudere il file!");
        return FILE_CLOSE_ERR;
    }

    return SUCCESS;
}

// Imposta il valore di un parametro ad un valore intero
// p_count è necessario per contare quanti parametri sono stati settati,
// per controllo validità.
ErrorCode set_parametro_int(int *p, int value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Parametro <%s> già inizializzato!", p_name);
        return PARAM_ALREADY_SET_ERR;
    }

    *p = value;
    (*p_count)++;

    return SUCCESS;
}

// Imposta il valore di un parametro ad un valore reale
// p_count è necessario per contare quanti parametri sono stati settati,
// per controllo validità.
ErrorCode set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    if(*p != -1) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Parametro <%s> già inizializzato!", p_name);
        return PARAM_ALREADY_SET_ERR;
    }

    *p = value;
    (*p_count)++;

    return SUCCESS;
}

// Legge il file di input contenete i parametri e inizializza gli stessi.
// Parsing effettuato con strtok.
ErrorCode recupero_dati(FILE *file){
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
        if(string_to_real(str_value, &value) != SUCCESS) {
            LOG_ERROR(">>>RESPONSABILE MENSA: Valore del parametro <%s> non valido!", parameter);
            return STR_TO_REAL_ERR;
        }

        // Filtraggio parametri ed impostazione dei valori
        if(equals(parameter, "SIM_DURATION")) {
            if(set_parametro_int(&SIM_DURATION, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "N_NANO_SECS")) {
            if(set_parametro_int(&N_NANO_SECS, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "OVERLOAD_THRESHOLD")) {
            if(set_parametro_int(&OVERLOAD_THRESHOLD, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_WORKERS")) {
            if(set_parametro_int(&NOF_WORKERS, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_USERS")) {
            if(set_parametro_int(&NOF_USERS, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_PRIMI")) {
            if(set_parametro_int(&NOF_WK_SEATS_PRIMI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_SECONDI")) {
            if(set_parametro_int(&NOF_WK_SEATS_SECONDI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_COFFEE")) {
            if(set_parametro_int(&NOF_WK_SEATS_COFFEE, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_WK_SEATS_CASSA")) {
            if(set_parametro_int(&NOF_WK_SEATS_CASSA, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_TABLE_SEATS")) {
            if(set_parametro_int(&NOF_TABLE_SEATS, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "NOF_PAUSE")) {
            if(set_parametro_int(&NOF_PAUSE, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "AVG_SRVC_PRIMI")) {
            if(set_parametro_int(&AVG_SRVC_PRIMI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "AVG_SRVC_SECONDI")) {
            if(set_parametro_int(&AVG_SRVC_SECONDI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "AVG_SRVC_COFFEE")) {
            if(set_parametro_int(&AVG_SRVC_COFFEE, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "AVG_SRVC_CASSA")) {
            if(set_parametro_int(&AVG_SRVC_CASSA, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "AVG_REFILL_PRIMI")) {
            if(set_parametro_int(&AVG_REFILL_PRIMI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "MAX_PORZIONI_PRIMI")) {
            if(set_parametro_int(&MAX_PORZIONI_PRIMI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "AVG_REFILL_SECONDI")) {
            if(set_parametro_int(&AVG_REFILL_SECONDI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "MAX_PORZIONI_SECONDI")) {
            if(set_parametro_int(&MAX_PORZIONI_SECONDI, (int)value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "PRICE_PRIMI")) {
            if(set_parametro_double(&PRICE_PRIMI, value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "PRICE_SECONDI")) {
            if(set_parametro_double(&PRICE_SECONDI, value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else if(equals(parameter, "PRICE_COFFEE")) {
            if(set_parametro_double(&PRICE_COFFEE, value, parameter, &parameter_count) != SUCCESS) {
                return PARAM_ALREADY_SET_ERR;
            }
        } else {
            LOG_ERROR(">>>RESPONSABILE MENSA: Parametro <%s> non identificato!", parameter);
            return UNKNOWN_PARAM_ERR;
        }
    }

    // Controllo che tutti i parametri necessaria siano stati inizializzati
    if(parameter_count != PARAMETER_NUM) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Non sono stati inizializzati tutti i parametri!");
        return PARAM_NOT_INIT_ERR;
    }

    return SUCCESS;
}

// Legge il file menu.txt (argv[2]) e popola la struct Menu
void leggi_menu(FILE* file_menu, Menu* menu) {
    char line[MAX_LINE_LEN];
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci
    int categoria_corrente = -1;

    //Inizializza i conteggi
    menu->primi.conteggio = 0;
    menu->secondi.conteggio = 0;
    menu->dolci.conteggio = 0;

    //Lettura del file riga per riga
    while (fgets(line, MAX_LINE_LEN, file_menu)) {
        //Rimozione dell'invio: strcspn trova la posizione del primo '\n' e la sostituisce con '\0'
        line[strcspn(line, "\n")] = 0;

        //Identificazione della categoria
        if (strstr(line, "PRIMI")) {
            categoria_corrente = 0;
        } else if (strstr(line, "SECONDI")) {
            categoria_corrente = 1;
        } else if (strstr(line, "DOLCI")) {
            categoria_corrente = 2;
        } else if (categoria_corrente != -1 && strlen(line) > 0) {
            //Aggiungi piatto alla categoria corrente
            switch (categoria_corrente) {
                case 0:
                    if(menu->primi.conteggio < MAX_DISHES){
                        strcpy(menu->primi.piatti[menu->primi.conteggio], line);
                        menu->primi.conteggio++;
                    }
                    break;
                case 1:
                    if(menu->secondi.conteggio < MAX_DISHES){
                        strcpy(menu->secondi.piatti[menu->secondi.conteggio], line);
                        menu->secondi.conteggio++;
                    }
                    break;
                case 2:
                    if(menu->dolci.conteggio < MAX_DISHES){
                        strcpy(menu->dolci.piatti[menu->dolci.conteggio], line);
                        menu->dolci.conteggio++;
                    }
                    break;
            }
        }
    }
}

/*void stampa_menu(Menu* menu) {
    printf("--- MENU SALVATO ---\n");
    
    printf("\nI PRIMI (%d piatti):\n", menu->primi.conteggio);
    for(int i = 0; i < menu->primi.conteggio; i++) {
        printf(" - %s\n", menu->primi.piatti[i]);
    }

    printf("\nI SECONDI (%d piatti):\n", menu->secondi.conteggio);
    for(int i = 0; i < menu->secondi.conteggio; i++) {
        printf(" - %s\n", menu->secondi.piatti[i]);
    }

    printf("\nI DOLCI (%d piatti):\n", menu->dolci.conteggio);
    for(int i = 0; i < menu->dolci.conteggio; i++) {
        printf(" - %s\n", menu->dolci.piatti[i]);
    }
}*/

// Effettua una fork() su operatore mensa e esegue, il processo specificato, con execve
ErrorCode crea_sub_processo(const char *process, char *const *argv) {
    switch(fork()) {
        case -1:
            LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile forkare il processo RESPONSABILE MENSA!");
            return FORK_ERR;

        case 0:
            execve(process, argv, NULL);
            return EXECVE_ERR;

        default:
            break;
    }

    return SUCCESS;
}

// Crea il numero minimo di operatori per coprire tutte le stazioni di distribuzione
ErrorCode crea_operatori_minimi(int sem_id) {
    //Controllo sul numero iniziali di lavoratori
    if(NOF_WORKERS < MIN_NOF_WORKERS) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di lavoratori insufficiente per coprire tutte le postazioni!");
        return NOT_ENOUGH_WORKERS_ERR;
    }

    for(int k = 0; k < NUM_STAZIONI_DISTRIBUZIONE; k++) {
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_operatore[3] = {"operatore", tipologie_stazioni[k].name, sem_id_str};

        ErrorCode err = crea_sub_processo("./bin/operatore", argv_operatore);
        if(err == EXECVE_ERR) {
            LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile creare OPERATORE numero %d!", k + 1);
            return err;
        } else if(err != SUCCESS) {
            return err;
        }
    }

    return SUCCESS;
}

// Compare utilizzata da qsort per ordinare le stazioni in base alla priorità
// Ordine inverso (Numero più grande -> maggiore priorità)
int compare_tipologie_stazioni(const void *a, const void *b) {
    return ((const PriorStazione *)b)->priority - ((const PriorStazione *)a)->priority;
}

// Crea i restanti operatori mancanti e gli assegna in base alla priorità delle stazioni di distribuzione
ErrorCode crea_operatori_con_priorita(int sem_id) {
    // Assegnazione valore di priorità alle stazioni
    tipologie_stazioni[0].priority = AVG_SRVC_PRIMI;
    tipologie_stazioni[1].priority = AVG_SRVC_SECONDI;
    tipologie_stazioni[2].priority = AVG_SRVC_COFFEE;
    tipologie_stazioni[3].priority = AVG_SRVC_CASSA;

    // Riordina le tipologie delle stazioni in base al tempo di servizio maggiore.
    // Utilizzo di qsort.
    qsort(tipologie_stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(PriorStazione), compare_tipologie_stazioni);

    //Assegna gli operatori alle stazioni, considerando la priorità
    int i = NOF_WORKERS - MIN_NOF_WORKERS;
    int k = 0;
    while(i > 0) {
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_operatore[3] = {"operatore", tipologie_stazioni[k].name, sem_id_str};

        ErrorCode err = crea_sub_processo("./bin/operatore", argv_operatore);
        if(err == EXECVE_ERR) {
            LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile creare OPERATORE numero %d!", k + 1);
            return err;
        } else if(err != SUCCESS) {
            return err;
        }

        i--;
        // Controllo che k sia in [0, NUM_STAZIONI_DISTRIBUZIONE] (Per non leggere fuori dall'array delle tipologie)
        k = (k == NUM_STAZIONI_DISTRIBUZIONE - 1) ? 0 : k + 1;
    }

    return SUCCESS;
}

// Crea i processi di tipo utente
ErrorCode crea_utenti(int sem_id) {
    for(int k = 0; k < NOF_USERS; k++) {
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_utente[2] = {"utente", sem_id_str};

        ErrorCode err = crea_sub_processo("./bin/utente", argv_utente);
        if(err == EXECVE_ERR) {
            LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile creare UTENTE numero %d!", k + 1);
            return err;
        } else if(err != SUCCESS) {
            return err;
        }
    }

    return SUCCESS;
}

// Funzione che libera tutte le risorse: heap, IPC, file, ...
void free_all_resources(void) {
    if(file_config_dati) {
        chiusura_file(file_config_dati);
    }

    if(file_menu) {
        chiusura_file(file_menu);
    }

    if(!semaforo_distruzione(sem_id_operatori)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile distruggere il semaforo degli operatori!");
    }

    if(!semaforo_distruzione(sem_id_utenti)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile distruggere il semaforo degli utenti!");
    }
}

// Entry point della simulazione. Alloca operatori, utenti, risorse e gestisce gli errori.
int main(int argc, char *argv[]) {
    Menu menu_del_giorno;

    atexit(free_all_resources);

    if(argc != ARGC_COUNT) {
        LOG_ERROR(
            ">>>RESPONSABILE MENSA: Numero di argomenti errato!\n"
            ">>>RESPONSABILE MENSA: SINOSSI -> %s <file_parametri> <file_menu>",
            argv[0]
        )
        exit(EXIT_FAILURE);
    }

    if(apertura_file(&file_config_dati, argv[1], "rt") != SUCCESS) {
        exit(EXIT_FAILURE);
    }
    if(recupero_dati(file_config_dati) != SUCCESS) {
        exit(EXIT_FAILURE);
    }

    if(apertura_file(&file_menu, argv[2], "rt") != SUCCESS) {
        exit(EXIT_FAILURE);
    }
    leggi_menu(file_menu, &menu_del_giorno);
    //stampa_menu(&menu_del_giorno);
    
    //apertura_file(&file_stat, "statistiche.txt", "w");
    //chiusura_file(file_stat);

    sem_id_operatori = semaforo_creazione(1);
    if(sem_id_operatori == -1) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile inizializzare semaforo operatori!");
        exit(EXIT_FAILURE);
    }
    LOG(">>>RESPONSABILE MENSA: Semaforo operatori inizializzato!");

    sem_id_utenti = semaforo_creazione(1);
    if(sem_id_utenti == -1) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile inizializzare semaforo utenti!");
        exit(EXIT_FAILURE);
    }
    LOG(">>>RESPONSABILE MENSA: Semaforo utenti inizializzato!");

    if(!semaforo_set_value(sem_id_operatori, 0, NOF_WORKERS)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile impostare il semaforo degli operatori!");
        exit(EXIT_FAILURE);
    }

    if(!semaforo_set_value(sem_id_utenti, 0, NOF_USERS)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile impostare il semaforo degli utenti!");
        exit(EXIT_FAILURE);
    }

    //Creazione numero minimo di operatori
    if(crea_operatori_minimi(sem_id_operatori) != SUCCESS) {
        exit(EXIT_FAILURE);
    }

    //Creazione numero di operatori rimanenti (con priorità)
    if(crea_operatori_con_priorita(sem_id_operatori) != SUCCESS) {
        exit(EXIT_FAILURE);
    }

    if(!semaforo_attesa(sem_id_operatori, 0)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile effettuare l'attesa sul semaforo degli operatori!");
        exit(EXIT_FAILURE);
    }

    //Creazione degli utenti
    if(crea_utenti(sem_id_utenti) != SUCCESS) {
        exit(EXIT_FAILURE);
    }

    if(!semaforo_attesa(sem_id_utenti, 0)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile effettuare l'attesa sul semaforo degli utenti!");
        exit(EXIT_FAILURE);
    }

    LOG( "--- INIZIALIZZAZIONE TERMINATA ---");

    return EXIT_SUCCESS;
}
