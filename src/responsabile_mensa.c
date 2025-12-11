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
#define MAX_DISHES 16
// Numero minimo di piatti per categoria
#define MIN_DISHES_PER_CATEGORY 2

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
    char piatti[MAX_DISHES][MAX_LINE_LEN]; // Elenco di piatti per categoria
    int quant[MAX_DISHES];                 // Quantità disponibile per ogni piatto
    int num;                               // Dimensione array elenco di piatti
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
            return PARAM_UNKNOWN_ERR;
        }
    }

    // Controllo che tutti i parametri necessaria siano stati inizializzati
    if(parameter_count != PARAMETER_NUM) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Non sono stati inizializzati tutti i parametri!");
        return PARAM_NOT_INIT_ERR;
    }

    return SUCCESS;
}

ErrorCode controllo_parametri(void) {
    // Controllo sulla durata della simulazione
    if(SIM_DURATION <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di giorni della simulazioni insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo sul numero di durata (ns) dei minuti
    if(N_NANO_SECS <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore (ns) della durata di un minuto insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo sul valore di soglia degli utenti in attesa
    // NON È NECESSARIO (già fatto in recupero_dati)
    if(OVERLOAD_THRESHOLD < 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore della soglia non valido!");
        return PARAM_INVALID_ERR;
    }

    //Controllo sul numero minimo di lavoratori
    if(NOF_WORKERS < MIN_NOF_WORKERS) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di operatori insufficiente per coprire tutte le postazioni!");
        return PARAM_INVALID_ERR;
    }

    //Controllo sul numero minimo di utenti
    // Si può avere 0?
    if(NOF_USERS <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di utenti insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo sul numero di posti di lavoro per gli operatori
    if(NOF_WK_SEATS_PRIMI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di posti nella stazione PRIMI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(NOF_WK_SEATS_SECONDI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di posti nella stazione SECONDI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(NOF_WK_SEATS_COFFEE <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di posti nella stazione DOLCI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(NOF_WK_SEATS_CASSA <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di posti alla CASSA insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo valore numero di tavoli
    if(NOF_TABLE_SEATS <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di tavoli insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo del valore di pause giornaliere
    // Si può avere 0 pause?
    if(NOF_PAUSE <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di pause giornaliere insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo dei valori medi per tipologia servizio
    // Si può avere 0?
    if(AVG_SRVC_PRIMI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore medio tempo (m) erogazione PRIMI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(AVG_SRVC_SECONDI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore medio tempo (m) erogazione SECONDI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(AVG_SRVC_COFFEE <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore medio tempo (m) erogazione DOLCI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(AVG_SRVC_CASSA <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore medio tempo (m) erogazione CASSA insufficiente!");
        return PARAM_INVALID_ERR;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero PRIMI
    if(MAX_PORZIONI_PRIMI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore massimo rifornimento giornaliero PRIMI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(AVG_REFILL_PRIMI <= 0 || AVG_REFILL_PRIMI > MAX_PORZIONI_PRIMI) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore rifornimento periodico PRIMI non valido!");
        return PARAM_INVALID_ERR;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero SECONDI
    if(MAX_PORZIONI_SECONDI < 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore massimo rifornimento giornaliero SECONDI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(AVG_REFILL_SECONDI <= 0 || AVG_REFILL_SECONDI > MAX_PORZIONI_SECONDI) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore rifornimento periodico SECONDI non valido!");
        return PARAM_INVALID_ERR;
    }

    // Controllo valori dei prezzi
    if(PRICE_PRIMI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore del prezzo PRIMI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(PRICE_SECONDI <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore del prezzo dei SECONDI insufficiente!");
        return PARAM_INVALID_ERR;
    }
    if(PRICE_COFFEE <= 0) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Valore del prezzo dei DOLCI insufficiente!");
        return PARAM_INVALID_ERR;
    }

    return SUCCESS;
}

// Legge il file menu.txt (argv[2]) e popola la struct Menu
ErrorCode leggi_menu(FILE *file_menu, Menu *menu) {
    char line[MAX_LINE_LEN];
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci
    int categoria_corrente = -1;

    menu->primi.num = 0;
    memset(menu->primi.quant, MAX_DISHES, sizeof(int));

    menu->secondi.num = 0;
    memset(menu->secondi.quant, MAX_DISHES, sizeof(int));

    menu->dolci.num = 0;
    memset(menu->dolci.quant, MAX_DISHES, sizeof(int));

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
                    LOG_ERROR(">>>RESPONSABILE MENSA: Categoria PRIMI duplicata o in posizione errata!")
                    return MENU_BAD_FORMAT_ERR;
                }

                categoria_corrente = 0;
            } else if(equals(line, "- SECONDI -")) {
                if(categoria_corrente != 0) {
                    LOG_ERROR(">>>RESPONSABILE MENSA: Categoria SECONDI duplicata, in posizione errata o categoria PRIMI mancante!");
                    return MENU_BAD_FORMAT_ERR;
                }

                categoria_corrente = 1;
            } else if(equals(line, "- DOLCI -")) {
                if(categoria_corrente != 1) {
                    LOG_ERROR(">>>RESPONSABILE MENSA: Categoria DOLCI duplicata, in posizione errata o categoria SECONDI mancante!");
                    return MENU_BAD_FORMAT_ERR;
                }

                categoria_corrente = 2;
            } else {
                LOG_ERROR(">>>RESPONSABILE MENSA: Categoria <%s> non valida o mal formattata!", line);
                return MENU_BAD_FORMAT_ERR;
            }
        } else {
            switch(categoria_corrente) {
                case 0:
                    if(menu->primi.num >= MAX_DISHES) {
                        LOG_ERROR(">>>RESPONSABILE MENSA: Numero massimo di primi raggiunto!");
                        return MENU_OVERFLOW_ERR;
                    }

                    strcpy(menu->primi.piatti[menu->primi.num], line);
                    menu->primi.quant[menu->primi.num] = AVG_REFILL_PRIMI; // Andrà spostato in funzione separata
                    menu->primi.num++;
                    break;

                case 1:
                    if(menu->secondi.num >= MAX_DISHES) {
                        LOG_ERROR(">>>RESPONSABILE MENSA: Numero massimo di secondi raggiunto!");
                        return MENU_OVERFLOW_ERR;
                    }

                    strcpy(menu->secondi.piatti[menu->secondi.num], line);
                    menu->secondi.quant[menu->secondi.num] = AVG_REFILL_SECONDI; // Andrà spostato in funzione separata
                    menu->secondi.num++;
                    break;

                case 2:
                    if(menu->dolci.num >= MAX_DISHES) {
                        LOG_ERROR(">>>RESPONSABILE MENSA: Numero massimo di dolci raggiunto!");
                        return MENU_OVERFLOW_ERR;
                    }

                    strcpy(menu->dolci.piatti[menu->dolci.num], line);
                    menu->dolci.quant[menu->dolci.num] = -1;
                    menu->dolci.num++;
                    break;

                // Piatti senza categoria
                default:
                    LOG_ERROR(">>>RESPONSABILE MENSA: Individuati dei piatti non categorizzati!");
                    return MENU_BAD_FORMAT_ERR;
            }
        }
    }

    // Controllo numero minimo di piatti per categoria
    if(menu->primi.num < MIN_DISHES_PER_CATEGORY) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero PRIMI insufficiente!");
        return MENU_NOT_ENOUGH_DISHES_ERR;
    }
    if(menu->secondi.num < MIN_DISHES_PER_CATEGORY) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero SECONDI insufficiente!");
        return MENU_NOT_ENOUGH_DISHES_ERR;
    }
    if(menu->dolci.num < MIN_DISHES_PER_CATEGORY) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero DOLCI insufficiente!");
        return MENU_NOT_ENOUGH_DISHES_ERR;
    }

    // Controllo numero di categorie esatte
    if(categoria_corrente != 2) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Numero di categorie errato!");
        return MENU_BAD_FORMAT_ERR;
    }

    return SUCCESS;
}

void stampa_menu(Menu *menu) {
    LOG("--- MENU SALVATO ---");
    
    LOG("\nI PRIMI (%d piatti):", menu->primi.num);
    for(int i = 0; i < menu->primi.num; i++) {
        printf(" - %s: %d disponibili\n", menu->primi.piatti[i], menu->primi.quant[i]);
    }

    LOG("\nI SECONDI (%d piatti):", menu->secondi.num);
    for(int i = 0; i < menu->secondi.num; i++) {
        printf(" - %s: %d disponibili\n", menu->secondi.piatti[i], menu->secondi.quant[i]);
    }

    LOG("\nI DOLCI (%d piatti):", menu->dolci.num);
    for(int i = 0; i < menu->dolci.num; i++) {
        printf(" - %s: %d disponibili\n", menu->dolci.piatti[i], menu->dolci.quant[i]);
    }

    LOG("");
}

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

    if(sem_id_operatori != -1 && !semaforo_distruzione(sem_id_operatori)) {
        LOG_ERROR(">>>RESPONSABILE MENSA: Impossibile distruggere il semaforo degli operatori!");
    }

    if(sem_id_utenti != -1 && !semaforo_distruzione(sem_id_utenti)) {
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
    if(controllo_parametri() != SUCCESS) {
        exit(EXIT_FAILURE);
    }

    if(apertura_file(&file_menu, argv[2], "rt") != SUCCESS) {
        exit(EXIT_FAILURE);
    }
    if(leggi_menu(file_menu, &menu_del_giorno) != SUCCESS) {
        exit(EXIT_FAILURE);
    }
    stampa_menu(&menu_del_giorno);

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
