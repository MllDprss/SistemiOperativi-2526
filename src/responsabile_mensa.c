#include <unistd.h>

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
// Id dei semafori
int id_sem_operatori = -1;
int id_sem_utenti = -1;

// Id delle memorie condivise
int id_shmem_stat = -1;
int id_shmem_menu = -1;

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

// --- FUNZIONI ---
// Apertura del file
int apertura_file(FILE **file, char const *name, char *method) {
    *file = fopen(name, method);

    if(!*file) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore nell'apertura del file!");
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
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> già inizializzato!", p_name);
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
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> già inizializzato!", p_name);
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

int controllo_parametri(void) {
    // Controllo sulla durata della simulazione
    if(SIM_DURATION <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di giorni della simulazioni insufficiente!");
        return 0;
    }

    // Controllo sul numero di durata (ns) dei minuti
    if(N_NANO_SECS <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore (ns) della durata di un minuto insufficiente!");
        return 0;
    }

    // Controllo sul valore di soglia degli utenti in attesa
    if(OVERLOAD_THRESHOLD < 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore della soglia non valido!");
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
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione PRIMI insufficiente!");
        return 0;
    }
    if(NOF_WK_SEATS_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione SECONDI insufficiente!");
        return 0;
    }
    if(NOF_WK_SEATS_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti nella stazione DOLCI insufficiente!");
        return 0;
    }
    if(NOF_WK_SEATS_CASSA <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di posti alla CASSA insufficiente!");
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
        LOG_ERROR("RESPONSABILE MENSA", "Valore medio tempo (m) erogazione PRIMI insufficiente!");
        return 0;
    }
    if(AVG_SRVC_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore medio tempo (m) erogazione SECONDI insufficiente!");
        return 0;
    }
    if(AVG_SRVC_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore medio tempo (m) erogazione DOLCI insufficiente!");
        return 0;
    }
    if(AVG_SRVC_CASSA <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore medio tempo (m) erogazione CASSA insufficiente!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero PRIMI
    if(MAX_PORZIONI_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore massimo rifornimento giornaliero PRIMI insufficiente!");
        return 0;
    }
    if(AVG_REFILL_PRIMI <= 0 || AVG_REFILL_PRIMI > MAX_PORZIONI_PRIMI) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore rifornimento periodico PRIMI non valido!");
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero SECONDI
    if(MAX_PORZIONI_SECONDI < 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore massimo rifornimento giornaliero SECONDI insufficiente!");
        return 0;
    }
    if(AVG_REFILL_SECONDI <= 0 || AVG_REFILL_SECONDI > MAX_PORZIONI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore rifornimento periodico SECONDI non valido!");
        return 0;
    }

    // Controllo valori dei prezzi
    if(PRICE_PRIMI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo PRIMI insufficiente!");
        return 0;
    }
    if(PRICE_SECONDI <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo dei SECONDI insufficiente!");
        return 0;
    }
    if(PRICE_COFFEE <= 0) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore del prezzo dei DOLCI insufficiente!");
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
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria PRIMI duplicata o in posizione errata!");
                    return 0;
                }

                categoria_corrente = 0;
            } else if(equals(line, "- SECONDI -")) {
                if(categoria_corrente != 0) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria SECONDI duplicata, in posizione errata o categoria PRIMI mancante!");
                    return 0;
                }

                categoria_corrente = 1;
            } else if(equals(line, "- DOLCI -")) {
                if(categoria_corrente != 1) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria DOLCI duplicata, in posizione errata o categoria SECONDI mancante!");
                    return 0;
                }

                categoria_corrente = 2;
            } else if(equals(line, "- CAFFE' -")) {
                if(categoria_corrente != 2) {
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria CAFFE' duplicata, in posizione errata o categoria DOLCI mancante!");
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
                    menu->primi.quant[menu->primi.num] = AVG_REFILL_PRIMI; // Andrà spostato in funzione separata
                    menu->primi.num++;
                    break;

                case 1:
                    if(menu->secondi.num >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di secondi raggiunto!");
                        return 0;
                    }

                    strcpy(menu->secondi.piatti[menu->secondi.num], line);
                    menu->secondi.quant[menu->secondi.num] = AVG_REFILL_SECONDI; // Andrà spostato in funzione separata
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
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di dolci raggiunto!");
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
        LOG_ERROR("RESPONSABILE MENSA", "Numero PRIMI insufficiente!");
        return 0;
    }
    if(menu->secondi.num < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero SECONDI insufficiente!");
        return 0;
    }
    if(menu->dolci.num < MIN_DISHES_DOLCI_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero DOLCI insufficiente!");
        return 0;
    }
    if(menu->caffe.num < MIN_DISHES_DOLCI_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero CAFFE insufficiente!");
        return 0;
    }

    return 1;
}

void stampa_menu(Menu *menu) {
    printf("--- MENU SALVATO ---\n");
    
    printf("\nI PRIMI (%d piatti):\n", menu->primi.num);
    for(int i = 0; i < menu->primi.num; i++) {
        printf(" - %s: %d disponibili\n", menu->primi.piatti[i], menu->primi.quant[i]);
    }

    printf("\nI SECONDI (%d piatti):\n", menu->secondi.num);
    for(int i = 0; i < menu->secondi.num; i++) {
        printf(" - %s: %d disponibili\n", menu->secondi.piatti[i], menu->secondi.quant[i]);
    }

    printf("\nI DOLCI (%d piatti):\n", menu->dolci.num);
    for(int i = 0; i < menu->dolci.num; i++) {
        printf(" - %s: %d disponibili\n", menu->dolci.piatti[i], menu->dolci.quant[i]);
    }

    printf("\nI CAFFE (%d piatti):\n", menu->caffe.num);
    for(int i = 0; i < menu->caffe.num; i++) {
        printf(" - %s: %d disponibili\n", menu->caffe.piatti[i], menu->caffe.quant[i]);
    }

    puts("");
}

// Enum usata per gli errori di crea_sub_processo
typedef enum {
    SP_SUCCESS = 0,
    SP_FORK_ERR,
    SP_EXECVE_ERR
} sperr_t;
// Effettua una fork() su operatore mensa e esegue, il processo specificato, con execve
sperr_t crea_sub_processo(const char *process, char *const *argv) {
    switch(fork()) {
        case -1:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile forkare il processo RESPONSABILE MENSA!");
            return SP_FORK_ERR;

        case 0:
            execve(process, argv, NULL);
            return SP_EXECVE_ERR;

        default:
            break;
    }

    return SP_SUCCESS;
}

// Crea il numero minimo di operatori per coprire tutte le stazioni di distribuzione
int crea_operatori_minimi(int sem_id) {
    for(int k = 0; k < NUM_STAZIONI_DISTRIBUZIONE; k++) {
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_operatore[ARG_COUNT_OPERATORE] = {"operatore", tipologie_stazioni[k].name, sem_id_str};

        sperr_t err = crea_sub_processo("./bin/operatore", argv_operatore);
        if(err == SP_EXECVE_ERR) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare OPERATORE numero %d!", k + 1);
            return 0;
        } else if(err != SP_SUCCESS) {
            return 0;
        }
    }

    return 1;
}

// Compare utilizzata da qsort per ordinare le stazioni in base alla priorità
// Ordine inverso (Numero più grande -> maggiore priorità)
int compare_tipologie_stazioni(const void *a, const void *b) {
    return ((const PriorStazione *)b)->priority - ((const PriorStazione *)a)->priority;
}

// Crea i restanti operatori mancanti e gli assegna in base alla priorità delle stazioni di distribuzione
int crea_operatori_con_priorita(int sem_id) {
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
        char *argv_operatore[ARG_COUNT_OPERATORE] = {"operatore", tipologie_stazioni[k].name, sem_id_str};

        sperr_t err = crea_sub_processo("./bin/operatore", argv_operatore);
        if(err == SP_EXECVE_ERR) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare OPERATORE numero %d!", k + 1);
            return 0;
        } else if(err != SP_SUCCESS) {
            return 0;
        }

        i--;
        // Controllo che k sia in [0, NUM_STAZIONI_DISTRIBUZIONE] (Per non leggere fuori dall'array delle tipologie)
        k = (k == NUM_STAZIONI_DISTRIBUZIONE - 1) ? 0 : k + 1;
    }

    return 1;
}

// Crea i processi di tipo utente
int crea_utenti(int sem_id) {
    for(int k = 0; k < NOF_USERS; k++) {
        char sem_id_str[MAX_LINE_LEN]; sprintf(sem_id_str, "%d", sem_id);
        char *argv_utente[ARG_COUNT_UTENTE] = {"utente", sem_id_str};

        sperr_t err = crea_sub_processo("./bin/utente", argv_utente);
        if(err == SP_EXECVE_ERR) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare UTENTE numero %d!", k + 1);
            return 0;
        } else if(err != SP_SUCCESS) {
            return 0;
        }
    }

    return 1;
}

// Funzione che libera tutte le risorse: heap, IPC, file, ...
void free_all_resources(void) {
    if(id_sem_operatori != -1) {
        if(!sem_destroy(id_sem_operatori)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo degli operatori!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Semaforo degli operatori distrutto!");
        }
    }

    if(id_sem_utenti != -1) {
        if(!sem_destroy(id_sem_utenti)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere il semaforo degli utenti!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Semaforo degli utenti distrutto!");
        }
    }

    if(id_shmem_stat != -1) {
        if(!shmem_destroy(id_shmem_stat)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere la memoria condivisa delle statistiche!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Segmento di memoria condivisa delle statistiche distrutta!");
        }
    }

    if(id_shmem_menu != -1) {
        if(!shmem_destroy(id_shmem_menu)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile distruggere la memoria condivisa del menu!");
        } else {
            LOG_WARNING("RESPONSABILE MENSA", "Segmento di memoria condivisa del menu distrutta!");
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

    if(argc != ARG_COUNT_RESPONSABILE_MENSA) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di argomenti errato! SINOSSI: %s <file_parametri> <file_menu>", argv[0]);
        exit(EXIT_FAILURE);
    }

    if(apertura_file(&file_config_dati, argv[1], "rt") != 1) {
        exit(EXIT_FAILURE);
    }
    if(recupero_dati(file_config_dati) != 1) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_config_dati)) {
        exit(EXIT_FAILURE);
    }
    if(controllo_parametri() != 1) {
        exit(EXIT_FAILURE);
    }

    if(apertura_file(&file_menu, argv[2], "rt") != 1) {
        exit(EXIT_FAILURE);
    }
    if(leggi_menu(file_menu, &menu_del_giorno) != 1) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_menu)) {
        exit(EXIT_FAILURE);
    }
    stampa_menu(&menu_del_giorno);

    //apertura_file(&file_stat, "statistiche.txt", "w");
    //chiusura_file(file_stat);

    //Creazione dei semafori per operatori e utenti
    id_sem_operatori = sem_create(1);
    if(id_sem_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo operatori!");
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Semaforo operatori inizializzato!");

    id_sem_utenti = sem_create(1);
    if(id_sem_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare semaforo utenti!");
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Semaforo utenti inizializzato!");


    sem_err = sem_set_value(id_sem_operatori, 0, NOF_WORKERS);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di operatori troppo grande!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo degli operatori!");
        exit(EXIT_FAILURE);
    }

    sem_err = sem_set_value(id_sem_utenti, 0, NOF_USERS);
    if(sem_err == SEM_RANGE_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di utenti troppo grande!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il semaforo degli utenti!");
        exit(EXIT_FAILURE);
    }

    //Creazione numero minimo di operatori
    if(crea_operatori_minimi(id_sem_operatori) != 1) {
        exit(EXIT_FAILURE);
    }

    //Creazione numero di operatori rimanenti (con priorità)
    if(crea_operatori_con_priorita(id_sem_operatori) != 1) {
        exit(EXIT_FAILURE);
    }

    sem_err = sem_wait_zero(id_sem_operatori, 0, 5);
    if(sem_err == SEM_TIMEOUT_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tuti gli operatori, timeout raggiunto!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo degli operatori!");
        exit(EXIT_FAILURE);
    }

    //Creazione degli utenti
    if(crea_utenti(id_sem_utenti) != 1) {
        exit(EXIT_FAILURE);
    }

    sem_err = sem_wait_zero(id_sem_utenti, 0, 5);
    if(sem_err == SEM_TIMEOUT_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli utenti, timeout raggiunto!");
        exit(EXIT_FAILURE);
    } else if(sem_err != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo degli utenti!");
        exit(EXIT_FAILURE);
    }

    //Creazione memoria condivisa statistiche
    id_shmem_stat = shmem_create(sizeof(Statistiche));
    if(id_shmem_stat == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare la memoria condivisa per le statistiche!");
        exit(EXIT_FAILURE);
    }
    Statistiche *stat_shm = (Statistiche *)shmem_attach(id_shmem_stat);
    if(stat_shm == (void *)-1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile attaccare la memoria condivisa per le statistiche!");
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Memoria condivisa per le statistiche creata!");

    //Creazione memoria condivisa menu
    id_shmem_menu = shmem_create(sizeof(Menu));
    if(id_shmem_menu == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile creare la memoria condivisa per il menu!");
        exit(EXIT_FAILURE);
    }
    Menu *menu_shm = (Menu *)shmem_attach(id_shmem_menu);
    if(menu_shm == (void *)-1) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile attaccare la memoria condivisa per il menu!");
        exit(EXIT_FAILURE);
    }
    LOG_WARNING("RESPONSABILE MENSA", "Memoria condivisa per il menu creata!");

    LOG_WARNING("RESPONSABILE MENSA", "Inizializzazione terminata!");

    LOG_WARNING("RESPONSABILE MENSA", "Simulazione iniziata!");

    return EXIT_SUCCESS;
}
