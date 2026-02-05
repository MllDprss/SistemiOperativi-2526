#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- MACRO RESPONSABILE ---
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 24
// Numero minimo di lavoratori per coprire tutte le postazioni
#define MIN_NOF_WORKERS NUM_STAZIONI_DISTRIBUZIONE
// Numero minimo di nanosecondi in un minuto di simulazione
#define MIN_N_NANO_SECS 60
// Numero massimo di nanosecondi in un minuto di simulazione (tempi non fattibili oltre la soglia)
#define MAX_N_NANO_SECS 1000000000

// Ora di inizio lavoro OPERATORI
#define CLK_START_DAY_HH 10
#define CLK_START_DAY_MM  0
// Ora di apertura della mensa
#define CLK_OPEN_HH 12
#define CLK_OPEN_MM  0
// Ora di chiusura della mensa
#define CLK_CLOSE_HH 14
#define CLK_CLOSE_MM  0
// Ora di fine lavoro OPERATORI
#define CLK_END_DAY_HH 16
#define CLK_END_DAY_MM  0
// Range orario refill
#define CLK_REFILL_START_HH 11
#define CLK_REFILL_START_MM 50
#define CLK_REFILL_END_HH   13
#define CLK_REFILL_END_MM   50
#define CLK_REFILL_STEP_MM  10

// --- GLOBALI ---
// Parametri della simulazione
int SIM_DURATION = -1;
int N_NANO_SECS = -1;
int OVERLOAD_THRESHOLD = -1;

int MAX_USERS_PER_GROUP = -1;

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

int AVG_REFILL_TIME = -1;
int AVG_REFILL_PRIMI = -1;
int MAX_PORZIONI_PRIMI = -1;
int AVG_REFILL_SECONDI = -1;
int MAX_PORZIONI_SECONDI = -1;

double PRICE_PRIMI = -1;
double PRICE_SECONDI = -1;
double PRICE_COFFEE = -1;

// Array delle stazioni di distribuzione
Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

// Path del file per la generazione della chiave
char *ftok_file_path = NULL;

// Struttura gestione statistiche
Statistiche stat;

// Process group id dei processi figli (DEVE ESSERE INIZIALIZZATO a 0!)
pid_t pgid_figli = 0;

// Array assegnazioni operatori
TipoStazione *assegnazioni = NULL;

// --- RISORSE IPC ---
// Segmenti di memoria condivisa
shmem_seg shmem_statistiche = EMPTY_SHMEM_SEG;
shmem_seg shmem_stazioni    = EMPTY_SHMEM_SEG;
shmem_seg shmem_par_aux     = EMPTY_SHMEM_SEG;
shmem_seg shmem_sim_status  = EMPTY_SHMEM_SEG;

// Id dei semafori
int id_sem_sim_status                                  = -1;
int id_sem_ctrl_operatori                              = -1;
int id_sem_ctrl_utenti                                 = -1;
int id_sem_table_seats                                 = -1;
int id_sem_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};

// Id delle code messaggi
int id_mqueue_comunicazioni_resp                          = -1;
int id_mqueue_ticket_utenti                               = -1;
int id_mqueue_table_seats                                 = -1;
int id_mqueue_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};
int id_mqueue_assegnazione_operatori                      = -1;

// --- FUNZIONI ---
// Handler dei segnali del RESPONSABILE MENSA
void signal_handler(int sig) {
    if(sig == SIGTSTP) {
        LOG_ERROR("RESPONSABILE MENSA", "Non mi è consentito andare in pausa!");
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

    LOG_ERROR("RESPONSABILE MENSA", "Intercettato %s. Terminazione simulazione e rilascio risorse IPC!", str_sig);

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
int set_parametro_int(int *p, int value, const char *p_name, size_t *p_count) {
    /**
     * p_count è necessario per contare quanti parametri sono stati settati,
     * per controllo validità.
    */
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> già inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Imposta il valore di un parametro ad un valore reale
int set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    /**
     * p_count è necessario per contare quanti parametri sono stati settati,
     * per controllo validità.
    */
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> già inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Legge il file di input contenete i parametri e inizializza gli stessi.
int recupero_dati(FILE *file){
    char line[MAX_LINE_LEN];
    char *parameter, *str_value, *commento;
    double value;

    size_t parameter_count = 0;

    while(fgets(line, MAX_LINE_LEN, file)) {
        remove_crlf_from_line(line);

        parameter = strtok(line, ": \t\n\v\r");
        str_value = strtok(NULL, ": \t\n\v\r");
        commento = strtok(NULL, ": \t\n\v\r");

        // Linea mal formattata
        if(!parameter || !str_value) {
            continue;
        }

        // Commenti
        if(parameter[0] == ';' || parameter[0] == '#') {
            continue;
        } else if(commento && commento[0] != ';' && commento[0] != '#') {
            LOG_ERROR("RESPONSABILE MENSA", "Rilevata una stringa non commentata dopo il valore del parametro <%s>!", parameter);
            return 0;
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
        } else if(strequals(parameter, "MAX_USERS_PER_GROUP")) {
            if(!set_parametro_int(&MAX_USERS_PER_GROUP, (int)value, parameter, &parameter_count)) {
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
        } else if(strequals(parameter, "AVG_REFILL_TIME")) {
            if(!set_parametro_int(&AVG_REFILL_TIME, (int)value, parameter, &parameter_count)) {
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
    if(N_NANO_SECS > MAX_N_NANO_SECS) {
        LOG_ERROR("RESPONSABILE MENSA", "Valore, in nanosecondi, della durata di un minuto troppo elevato!");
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
    // -1: nessuna, 0: primi, 1: secondi, 2: dolci, 3: caffè
    int categoria_corrente = -1;

    stazioni[TS_PRIMI].num_piatti = 0;
    stazioni[TS_SECONDI].num_piatti = 0;
    stazioni[TS_CAFFE].num_piatti = 0;

    while(fgets(line, MAX_LINE_LEN, file_menu)) {
        remove_crlf_from_line(line);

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
                    LOG_ERROR("RESPONSABILE MENSA", "Categoria caffè duplicata, in posizione errata o categoria dolci mancante!");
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
                    if(stazioni[TS_CAFFE].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di dolci raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_CAFFE].piatti[stazioni[TS_CAFFE].num_piatti], line);
                    stazioni[TS_CAFFE].quant[stazioni[TS_CAFFE].num_piatti] = QT_INFINITA_PIATTI;
                    stazioni[TS_CAFFE].num_piatti++;
                    break;

                case 3:
                    if(stazioni[TS_CAFFE].num_piatti >= MAX_DISHES) {
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di caffè raggiunto!");
                        return 0;
                    }

                    strcpy(stazioni[TS_CAFFE].piatti[stazioni[TS_CAFFE].num_piatti], line);
                    stazioni[TS_CAFFE].quant[stazioni[TS_CAFFE].num_piatti] = QT_INFINITA_PIATTI;
                    stazioni[TS_CAFFE].num_piatti++;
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
    if(stazioni[TS_CAFFE].num_piatti < MIN_DISHES_DOLCI) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero dolci insufficiente!");
        return 0;
    }
    if(stazioni[TS_CAFFE].num_piatti < MIN_DISHES_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero caffè insufficiente!");
        return 0;
    }

    return 1;
}

// Inizializza la struttura delle stazioni ritiro piatti
void inizializza_stazioni(void) {
    stazioni[TS_PRIMI].tempo_medio_servizio = AVG_SRVC_PRIMI;
    stazioni[TS_PRIMI].posti_lavoro_totali = NOF_WK_SEATS_PRIMI;

    stazioni[TS_SECONDI].tempo_medio_servizio = AVG_SRVC_SECONDI;
    stazioni[TS_SECONDI].posti_lavoro_totali = NOF_WK_SEATS_SECONDI;

    stazioni[TS_CAFFE].tempo_medio_servizio = AVG_SRVC_COFFEE;
    stazioni[TS_CAFFE].posti_lavoro_totali = NOF_WK_SEATS_COFFEE;

    stazioni[TS_CASSA].tempo_medio_servizio = AVG_SRVC_CASSA;
    stazioni[TS_CASSA].posti_lavoro_totali = NOF_WK_SEATS_CASSA;
    stazioni[TS_CASSA].ricavo_totale = 0;
    stazioni[TS_CASSA].prezzi[TS_PRIMI] = PRICE_PRIMI;
    stazioni[TS_CASSA].prezzi[TS_SECONDI] = PRICE_SECONDI;
    stazioni[TS_CASSA].prezzi[TS_CAFFE] = PRICE_COFFEE;
}

// Inizializza tutte le risorse IPC necessarie (semafori, code di messaggi, segmenti di memoria condivisa)
int inizializza_risorse_ipc(void) {
    // -- SEGMENTI DI MEMORIA CONDIVISA --
    shmem_create(1, sizeof(Statistiche), ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_statistiche);

    shmem_create(NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni);
    inizializza_stazioni();
    shmem_write(&stazioni, &shmem_stazioni);

    shmem_create(1, sizeof(AuxParams), ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux);
    AuxParams aux = {.n_nano_secs = (uint64_t)N_NANO_SECS, .nof_pause = NOF_PAUSE, .nof_table_seats = NOF_TABLE_SEATS};
    shmem_write(&aux, &shmem_par_aux);

    shmem_create(1, sizeof(int), ftok_file_path, KEY_SHMEM_SIM_STATUS, &shmem_sim_status);
    shmem_write(&(int){SIM_STATUS_INIT_RESPONSABILE}, &shmem_sim_status);

    // -- SEMAFORI --
    id_sem_sim_status = sem_create(NUM_TIPO_PROCESSI, ftok_file_path, KEY_SEM_SIM_STATUS);

    id_sem_ctrl_operatori = sem_create(1, ftok_file_path, KEY_SEM_CTRL_OPERATORI);
    sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS);
    
    id_sem_ctrl_utenti = sem_create(1, ftok_file_path, KEY_SEM_CTRL_UTENTI);
    sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS);

    id_sem_table_seats = sem_create(NOF_TABLE_SEATS, ftok_file_path, KEY_SEM_TABLE_SEATS);
    sem_set_all(id_sem_table_seats, NOF_TABLE_SEATS, 1);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        int n_sem;
        switch(s) {
            case TS_PRIMI:
                n_sem = NOF_WK_SEATS_PRIMI;
                break;
            case TS_SECONDI:
                n_sem = NOF_WK_SEATS_SECONDI;
                break;
            case TS_CAFFE:
                n_sem = NOF_WK_SEATS_COFFEE;
                break;
            case TS_CASSA:
                n_sem = NOF_WK_SEATS_CASSA;
                break;
            default:
                n_sem = 1;
        }

        id_sem_seats_operatori[s] = sem_create(n_sem, ftok_file_path, GET_SEM_SEATS_OPERATORI_KEY(s));
        sem_set_all(id_sem_seats_operatori[s], n_sem, 1);

        id_sem_srvc_utenti[s] = sem_create(n_sem, ftok_file_path, GET_SEM_SRVC_UTENTI_KEY(s));
        sem_set_all(id_sem_srvc_utenti[s], n_sem, 0);
    }

    // -- CODE DI MESSAGGI --
    id_mqueue_comunicazioni_resp = mqueue_create(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    id_mqueue_ticket_utenti = mqueue_create(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    id_mqueue_table_seats = mqueue_create(ftok_file_path, KEY_MQUEUE_TABLE_SEATS);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        id_mqueue_seats_operatori[s] = mqueue_create(ftok_file_path, GET_MQUEUE_SEATS_OPERATORI_KEY(s));
        id_mqueue_srvc_utenti[s] = mqueue_create(ftok_file_path, GET_MQUEUE_SRVC_UTENTI_KEY(s));
    }

    id_mqueue_assegnazione_operatori = mqueue_create(ftok_file_path, KEY_MQUEUE_ASSEGNAZIONE_OPERATORI);

    return 1;
}

// Funzione che libera tutte le risorse allocate e uccide i processi OPERATORE e UTENTI
void libera_risorse_ipc(void) {
    // Invio segnale kill a OPERATORE e UTENTE (evita di lasciare processi zombi)
    kill(-pgid_figli, SIGKILL);

    // Rilascio allocazioni sull'heap
    if(assegnazioni) {
        free(assegnazioni);
    }

    // Rilascio risorse IPC
    // -- SEGMENTI DI MEMORIA CONDIVISA --
    shmem_destroy(&shmem_statistiche);
    shmem_destroy(&shmem_stazioni);
    shmem_destroy(&shmem_par_aux);
    shmem_destroy(&shmem_sim_status);

    // -- SEMAFORI --
    sem_destroy(id_sem_sim_status);
    sem_destroy(id_sem_ctrl_operatori);
    sem_destroy(id_sem_ctrl_utenti);
    sem_destroy(id_sem_table_seats);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        sem_destroy(id_sem_seats_operatori[s]);
        sem_destroy(id_sem_srvc_utenti[s]);
    }

    // -- CODE DI MESSAGGI --
    mqueue_destroy(id_mqueue_comunicazioni_resp);
    mqueue_destroy(id_mqueue_ticket_utenti);
    mqueue_destroy(id_mqueue_table_seats);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_destroy(id_mqueue_seats_operatori[s]);
        mqueue_destroy(id_mqueue_srvc_utenti[s]);
    }

    mqueue_destroy(id_mqueue_assegnazione_operatori);

    LOG_RSP("Tutte le risorse IPC sono state distrutte!");
}

// Inizializza l'array delle assegnazioni
void inizializza_array_assegnazioni(TipoStazione assegnazioni[], int nof_workers) {
    // Assegnazione numero minimo di lavoratori per coprire tutte le postazioni
    int offset = 0;
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        assegnazioni[offset] = s;
        offset++;
    }

    int restanti = nof_workers - MIN_NOF_WORKERS;

    // Assegnazione lavoratori restanti in base alla priorità
    double prior[NUM_STAZIONI_DISTRIBUZIONE] = {
        AVG_SRVC_PRIMI, AVG_SRVC_SECONDI, AVG_SRVC_COFFEE, AVG_SRVC_CASSA
    };
    double somma_prior = 0;
    for(int i = 0; i < NUM_STAZIONI_DISTRIBUZIONE; i++) {
        somma_prior += prior[i];
    }

    // Assegna proporzionalmente gli OPERATORI.
    // Effettua una divisione con troncamento, tenendo traccia dei resti
    int operatori_assegnati = 0;
    double scarti[NUM_STAZIONI_DISTRIBUZIONE];
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        double quota = restanti * prior[s] / somma_prior;
        for(int j = 0; j < (int)quota; j++) {
            assegnazioni[offset] = s;
            offset++;
        }
        scarti[s] = quota - (int)quota;
        operatori_assegnati += (int)quota;
    }

    // Assegna OPERATORI rimanenti tenendo conto degli scarti delle divisioni precedenti
    restanti -= operatori_assegnati;
    for(int i = 0; i < restanti; i++) {
        TipoStazione s = TS_PRIMI;
        for(TipoStazione j = TS_SECONDI; j <= TS_CASSA; j++) {
            if(scarti[j] > scarti[s]) {
                s = j;
            }
        }

        assegnazioni[offset] = s;
        offset++;

        scarti[s] = -1;
    }
}

// Mescola l'array delle assegnazioni e assegna gli OPERATORI
int assegna_operatori(TipoStazione assegnazioni[], int nof_workers) {
    OSPRequest request = {
        .type = OSP_TYP_ASSIGN_OPR,
        .client = getpid(),
        .payload = TS_NESSUNA
    };

    // Mescola l'array
    for(int i = nof_workers - 1; i > 0; i--) {
        int random_index = rand() % (i + 1);

        TipoStazione tmp = assegnazioni[i];
        assegnazioni[i] = assegnazioni[random_index];
        assegnazioni[random_index] = tmp;
    }

    // Comunica agli OPERATORI le assegnazioni
    for(int i = 0; i < nof_workers; i++) {
        request.payload = assegnazioni[i];

        if(mqueue_send(id_mqueue_assegnazione_operatori, request.type, &request, sizeof(OSPRequest)) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inviare messaggi nella coda assegnazioni OPERATORI!");
            return 0;
        }
    }

    return 1;
}

// Crea i processi di tipo OPERATORE
int inizializza_operatori(int nof_workers) {
    for(int i = 0; i < nof_workers; i++) {
        char *argv_operatore[ARG_COUNT_OPERATORE + 1] = {
            "operatore",
            ftok_file_path,
            NULL
        };

        if(!crea_sub_processo("./bin/operatore", argv_operatore, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare OPERATORE!");
            return 0;
        }
    }

    return 1;
}

// Crea i processi di tipo UTENTE
int inizializza_utenti(int nof_users) {
    for(int k = 0; k < nof_users; k++) {
        char *argv_utente[ARG_COUNT_UTENTE + 1] = {
            "utente",
            ftok_file_path,
            NULL
        };

        if(!crea_sub_processo("./bin/utente", argv_utente, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare UTENTE!");
            return 0;
        }
    }

    return 1;
}

// Rifornisce le scorte di PRIMI e SECONDI
int refill_stazioni_primi_secondi(const SimClock *clock) {
    if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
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

    for(int k = 0; k < stazioni[TS_SECONDI].num_piatti; k++) {
        if(stazioni[TS_SECONDI].quant[k] < MAX_PORZIONI_SECONDI) {
            stazioni[TS_SECONDI].quant[k] += genera_valore_intervallo(AVG_REFILL_SECONDI, 20);
            refill = 1;
        }
    }

    for(int k = 0; k < stazioni[TS_CAFFE].num_piatti ; k++) {
        stazioni[TS_CAFFE].quant[k] = QT_INFINITA_PIATTI;
    }

    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria condivisa delle stazioni!");
        return 0;
    }

    if(refill) {
        LOG_RSP("(%02d:%02d) Effettuato refill nelle stazioni PRIMI-SECONDI!" , get_clock_hours(clock), get_clock_minutes(clock));
    }

    return 1;
}

// Conta i piatti avanzati e aggiorna le statistiche
// int conta_piatti_avanzati(void) {
//     Statistiche stat;
    
//     if(shmem_read(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere le statistiche!");
//         return 0;
//     }
    
//     if(shmem_read(stazioni, NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), &shmem_stazioni) != SHM_SUCCESS) {
//         LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere le stazioni!");
//         return 0;
//     }
    
//     // PRIMI
//     for(int i = 0; i < stazioni[TS_PRIMI].num_piatti; i++) {
//         int avanzati = stazioni[TS_PRIMI].quant[i];
//         if(avanzati > 0) {
//             stat.num_primi_piatti_avanzati_tot += avanzati;
//             stat.num_primi_piatti_avanzati_day += avanzati;
//             stat.num_piatti_avanzati_tot += avanzati;
//             stat.num_piatti_avanzati_day += avanzati;
//         }
//     }
    
//     // SECONDI
//     for(int i = 0; i < stazioni[TS_SECONDI].num_piatti; i++) {
//         int avanzati = stazioni[TS_SECONDI].quant[i];
//         if(avanzati > 0) {
//             stat.num_secondi_piatti_avanzati_tot += avanzati;
//             stat.num_secondi_piatti_avanzati_day += avanzati;
//             stat.num_piatti_avanzati_tot += avanzati;
//             stat.num_piatti_avanzati_day += avanzati;
//         }
//     }
    
//     if(shmem_write(&stat, 1, sizeof(Statistiche), &shmem_stat) != SHM_SUCCESS) {
//         LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere le statistiche!");
//         return 0;
//     }
    
//     return 1;
// }

// Funzione che resetta i valori dei semafori delle stazioni e dei tavoli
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
            case TS_CAFFE:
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

int operazioni_chiusura_mensa(int *num_utenti_attesa) {
    *num_utenti_attesa = 0;

    // -- CONTEGGIO UTENTI --
    // Fermo gli utenti che vogliono comunicare posti liberi ai tavoli
    TNPRequest fake_tnp_request = {
        .type = TNP_TYP_INT_RECV,
        .client = getpid(),
        .payload = 0
    };

    mqueue_broadcast(id_mqueue_table_seats, fake_tnp_request.type, &fake_tnp_request, sizeof(TNPRequest), NOF_USERS);

    // Fermo gli operatori in modo che non accettino più utenti alle stazioni
    SIPRequest fake_sip_request = {
        .type = SIP_TYP_INT_SRVC,
        .client = getpid(),
        .payload = 0
    };

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_broadcast(id_mqueue_srvc_utenti[s], fake_sip_request.type, &fake_sip_request, sizeof(SIPRequest), NOF_USERS);
    }

    // Conto gli utenti in attesa ai tavoli
    TNPRequest tnp_request;
    TNPResponse fake_tnp_response;

    while(mqueue_receive_nowait(id_mqueue_table_seats, TNP_TYP_PROC_WAIT, &tnp_request, sizeof(TNPRequest)) != MQUEUE_EMPTY_ERR) {
        // Comunico all'utente di lasciare la coda
        fake_tnp_response = (TNPResponse){
            .type = tnp_request.client,
            .server = getpid(),
            .status_code = TNP_CODE_STOP_WAIT,
            .i_sem = -1
        };

        mqueue_send(id_mqueue_table_seats, fake_tnp_response.type, &fake_tnp_response, sizeof(TNPResponse));

        (*num_utenti_attesa)++;
    }

    SIPRequest sip_request;
    SIPResponse fake_sip_response;

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        // Conto gli utenti in attesa alla stazione s
        while(mqueue_receive_nowait(id_mqueue_srvc_utenti[s], SIP_TYP_PROC_WAIT, &sip_request, sizeof(SIPRequest)) != MQUEUE_EMPTY_ERR) {
            // Comunico all'utente di lasciare la coda
            fake_sip_response = (SIPResponse) {
                .type = sip_request.client,
                .server = getpid(),
                .status_code = SIP_CODE_STOP_WAIT,
                .i_sem = -1
            };

            mqueue_send(id_mqueue_srvc_utenti[s], fake_sip_response.type, &fake_sip_response, sizeof(SIPResponse));

            (*num_utenti_attesa)++;
        }
    }

    LOG_ERROR("DEBUG", "UTENTI IN ATTESA: %d", *num_utenti_attesa);

    // -- CONGEDO OPERATORI --
    WNPRequest wnp_request;
    WNPResponse fake_wnp_response;

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        while(mqueue_receive_nowait(id_mqueue_seats_operatori[s], WNP_TYP_PROC_WAIT, &wnp_request, sizeof(WNPRequest)) != MQUEUE_EMPTY_ERR) {
            // Comunico all'OPERATORE di lasciare la coda
            fake_wnp_response = (WNPResponse) {
                .type = wnp_request.client,
                .server = getpid(),
                .status_code = WNP_CODE_STOP_WAIT,
                .i_sem = -1
            };

            mqueue_send(id_mqueue_seats_operatori[s], fake_wnp_response.type, &fake_wnp_response, sizeof(WNPResponse));
        }
    }

    return 1;
}

void set_sim_time(SimClock *clock, int hour, int minute)
{
    if (!clock) return;
    if (hour < 0 || hour > 23) return;
    if (minute < 0 || minute > 59) return;

    uint64_t total_minutes = (uint64_t)hour * 60ULL + (uint64_t)minute;

    clock->clock = total_minutes * clock->n_nano_secs;
}

int attendi_inizializzazione_utenti(int nof_users) {
    if(sem_set_value(id_sem_ctrl_utenti, 0, nof_users) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo di controllo degli UTENTI!");
        return 0;
    }

    switch(sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            break;

        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli UTENTI!");
            return 0;

        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo UTENTI!");
            return 0;
    }

    return 1;
}

// Funzione che gestisce le comunicazioni dirette al RESPONSABILE MENSA
int gestione_comunicazioni_in_entrata(void) {
    MCPRequest request;
    MCPResponse response;

    mqerr_t err = mqueue_receive_nowait(id_mqueue_comunicazioni_resp, -MCP_TYP_COMM_DISRD, &request, sizeof(MCPRequest));

    if(err == MQUEUE_GENERIC_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile ricevere messaggi dalla coda per la comunicazione con il RESPONSABILE MENSA!");
        return 0;
    } else if(err == MQUEUE_EMPTY_ERR) {
        return 1;
    }

    // Lettura dello stato della simulazione
    int stato_simulazione;

    if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile leggere dalla memoria condivisa dello stato della simulazione!");
        return 0;
    }

    response = (MCPResponse){
        .type = request.client,
        .server = getpid(),
        .status_code = MCP_CODE_SUCCESS,
    };

    switch(request.type) {
        case MCP_TYP_PROC_INT:
            LOG_ERROR("RESPONSABILE MENSA", "Il processo figlio [%6d] si è interrotto inaspettatamente! Terminazione simulazione e rilascio risorse IPC!", request.client);
            return 0;

        case MCP_TYP_NEW_USRS:
            if(!CHECK_SIM_STATUS_FOR_NEW_USRS(stato_simulazione)) {
                response.status_code = MCP_CODE_OVERTIME;
            } else if(!inizializza_utenti(request.payload)) {
                response.status_code = MCP_CODE_ERROR;
                LOG_ERROR("RESPONSABILE MENSA", "Errore durante la creazione dei nuovi UTENTI!");
            } else {
                if(!attendi_inizializzazione_utenti(request.payload)) {
                    response.status_code = MCP_CODE_ERROR;
                } else {
                    NOF_USERS += request.payload;
                    LOG_RSP("Sono stati creati %ld nuovi UTENTI!", request.payload);
                }
            }
            break;

        case MCP_TYP_COMM_DISRD:
            if(CHECK_SIM_STATUS_FOR_COMM_DISRD(stato_simulazione)) {
                response.status_code = MCP_CODE_OVERTIME;
            } else {
                SIPRequest fake_sip_request = {
                    .type = SIP_TYP_COMM_DISRD,
                    .client = request.client,
                    .payload = request.payload
                };

                for(int i = 0; i < stazioni[TS_CASSA].posti_lavoro_totali; i++) {
                    if(mqueue_send(id_mqueue_srvc_utenti[TS_CASSA], fake_sip_request.type, &fake_sip_request, sizeof(SIPRequest)) != MQUEUE_SUCCESS) {
                        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inviare messaggi nella coda servizio UTENTI della stazione CASSA!");
                        response.status_code = MCP_CODE_ERROR;
                        break;
                    }
                }
            }
            break;

        default:
            break;
    }

    if(mqueue_send(id_mqueue_comunicazioni_resp, response.type, &response, sizeof(MCPResponse)) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile inviare messaggi nella coda per la comunicazione con il RESPONSABILE MENSA!");
        return 0;
    }

    return (response.status_code != MCP_CODE_ERROR) ? 1 : 0;
}

// Funzione per gestire la simulazione. Simula un orologio per scandire il tempo e invia segnali opportuni
int simulazione_mensa(void) {
    // Orologio simulazione
    SimClock clock = {.clock = 0, .day = 1, .n_nano_secs = (uint64_t)N_NANO_SECS};
    // Flag verifica sovraccarico
    int sovraccarico = 0;
    // Numero utenti in attesa alle code
    int num_utenti_attesa = 0;

    assegnazioni = (TipoStazione *)malloc(NOF_WORKERS * sizeof(TipoStazione));
    if(!assegnazioni) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile allocare l'array assegnazioni nell'heap!");
        return 0;
    }

    inizializza_array_assegnazioni(assegnazioni, NOF_WORKERS);

    do {
        if(!gestione_comunicazioni_in_entrata()) {
            return 0;
        }

        if(compare_clock_time(&clock, 0, 0) == 0) {
            // Mezzanotte
            if(shmem_write(&(int){SIM_STATUS_MIDNIGHT}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria condivisa dello stato della simulazione!");
                exit(EXIT_FAILURE);
            }

            LOG_RSP("(%02d:%02d) Inizio del giorno %d!", get_clock_hours(&clock), get_clock_minutes(&clock), clock.day);

            if(!resetta_semafori()) {
                return 0;
            }

            // Svuoto le code da eventuali messaggi rimasti
            mqueue_flush(id_mqueue_table_seats);
            mqueue_flush(id_mqueue_ticket_utenti);

            for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
                mqueue_flush(id_mqueue_srvc_utenti[s]);
                mqueue_flush(id_mqueue_seats_operatori[s]);
            }

            if(N_NANO_SECS == 1000000000)
            {set_sim_time(&clock, CLK_START_DAY_HH, CLK_START_DAY_MM);
            sleep_ns(10000000);}
        }

        if(compare_clock_time(&clock, CLK_START_DAY_HH, CLK_START_DAY_MM) == 0) {
            // Inizio orario di lavoro degli OPERATORI
            shmem_write(&(int){SIM_STATUS_START_DAY}, &shmem_sim_status);

            LOG_RSP("(%02d:%02d) Tutti gli OPERATORI si rechino al lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!assegna_operatori(assegnazioni, NOF_WORKERS)) {
                return 0;
            }

            sem_set_all(id_sem_sim_status, NUM_TIPO_PROCESSI, 0);
            sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS);

            if(N_NANO_SECS == 1000000000)
            {set_sim_time(&clock, CLK_OPEN_HH, CLK_OPEN_MM);
            sleep_ns(10000000);}
        }

        if(compare_clock_time(&clock, CLK_OPEN_HH, CLK_OPEN_MM) == 0) {
            // Orario di apertura della mensa agli UTENTI
            shmem_write(&(int){SIM_STATUS_OPEN}, &shmem_sim_status);

            LOG_RSP("(%02d:%02d) Apertura della mensa. Arrivano gli UTENTI!", get_clock_hours(&clock), get_clock_minutes(&clock));

            sem_set_all(id_sem_sim_status, NUM_TIPO_PROCESSI, 0);
            sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS);
            sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS);
        }

        // Test debug error
        if(compare_clock_time(&clock, CLK_OPEN_HH, CLK_OPEN_MM + 30) == 0) {
            char *argv[ARG_COUNT_ADD_NEW_USERS + 1] = {
                "add_new_users",
                "./input/token.key",
                "15",
                NULL
            };
            crea_sub_processo("./bin/add_new_users", argv, &pgid_figli);
        }

        if(compare_clock_time(&clock, CLK_CLOSE_HH, CLK_CLOSE_MM) == 0) {
            // Orario di chiusura della mensa agli UTENTI
            shmem_write(&(int){SIM_STATUS_CLOSE}, &shmem_sim_status);

            LOG_RSP("(%02d:%02d) Chiusura della mensa. Tutti gli UTENTI sono pregati di lasciare la mensa!", get_clock_hours(&clock), get_clock_minutes(&clock));

            sem_set_all(id_sem_sim_status, NUM_TIPO_PROCESSI, 0);
            sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS);
            sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS);

            operazioni_chiusura_mensa(&num_utenti_attesa);

            // Controllo sovraccarico
            if(num_utenti_attesa > OVERLOAD_THRESHOLD) {
                sovraccarico = 1;
            }

            // Conta i piatti avanzati prima della fine giornata
            // if(!conta_piatti_avanzati()) {
            //     return 0;
            // }
            
            // Leggi e stampa statistiche giornaliere
            // Statistiche stat_day;
            // if(shmem_read(&stat_day, 1, sizeof(Statistiche), &shmem_stat) == SHM_SUCCESS) {
            //     stampa_statistiche_giornaliere(&stat_day, clock.day);
            //     salva_statistiche_giornaliere_txt("output/statistiche.txt", &stat_day, clock.day);
            //     salva_statistiche_giornaliere_csv("output/statistiche_giornaliere.csv", &stat_day, clock.day);
                
            //     // Azzera statistiche giornaliere per il giorno successivo
            //     azzeramento_statistiche_giornaliere(&stat_day);
            //     shmem_write(&stat_day, 1, sizeof(Statistiche), &shmem_stat);
            // }
        }

        if(compare_clock_time(&clock, CLK_END_DAY_HH, CLK_END_DAY_MM) == 0) {
            // Fine orario lavoro OPERATORI
            shmem_write(&(int){SIM_STATUS_END_DAY}, &shmem_sim_status);

            LOG_RSP("(%02d:%02d) Tutti gli OPERATORI lascino le postazioni di lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock));

            sem_set_all(id_sem_sim_status, NUM_TIPO_PROCESSI, 0);
            sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS);

            if(sovraccarico) {
                break;
            }
        }

        // Gestione refill stazioni PRIMI e SECONDI
        if(in_range_clock_time(&clock, CLK_REFILL_STEP_MM, CLK_REFILL_START_HH, CLK_REFILL_START_MM, CLK_REFILL_END_HH, CLK_REFILL_END_MM)) {
            if(!refill_stazioni_primi_secondi(&clock)) {
                return 0;
            }
        }

        // Avanzamento orologio
        step_clock_time(&clock);
    } while(clock.day <= SIM_DURATION);

    // Stampa messaggio causa terminazione
    if(sovraccarico) {
        LOG_RSP("Fine simulazione causa SOVRACCARICO, numero utenti in attesa (%d) > soglia (%d)!", num_utenti_attesa, OVERLOAD_THRESHOLD);
    } else {
        LOG_RSP("Fine simulazione causa TIMEOUT, durata della simulazione %d giorni!", clock.day - 1);
    }

    return 1;
}

// Entry point del RESPONSABILE MENSA. Dirige la simulazione
int main(int argc, char *argv[]) {
    // -- DATI DEL RESPONSABILE MENSA --
    // File di configurazione e file del menu
    FILE *file_config_dati = NULL;
    FILE *file_menu = NULL;

    // -- INIZIALIZZAZIONI PRELIMINARI --
    // Impostazione funzione di uscita (libera risorse IPC e uccide i processi UTENTE e OPERATORE)
    atexit(libera_risorse_ipc);

    // Impostazione handle dei segnali
    handle_signal(SIGINT, signal_handler);
    handle_signal(SIGTERM, signal_handler);
    handle_signal(SIGTSTP, signal_handler);
    handle_signal(SIGQUIT, signal_handler);
    handle_signal(SIGHUP, signal_handler);
    handle_signal(SIGSEGV, signal_handler);
    handle_signal(SIGBUS, signal_handler);
    handle_signal(SIGABRT, signal_handler);
    handle_signal(SIGPIPE, SIG_IGN);

    // Rendo stdout non bufferizzato
    setvbuf(stdout, NULL, _IONBF, 0);

    // Generazione dell seed per numeri casuali
    srand(time(NULL) ^ getpid());

    // -- CONTROLLO SINOSSI DEL PROGRAMMA --
    // Controlli argomenti linea di comando
    if(argc != ARG_COUNT_RESPONSABILE_MENSA) {
        LOG_ERROR("RESPONSABILE MENSA", "Numero di argomenti errato! SINOSSI: %s <file_chiave> <file_parametri> <file_menu>", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Impostazione del percorso del file utilizzato da ftok()
    ftok_file_path = argv[1];

    // -- LETTURA DEI FILE DI CONFIGURAZIONE --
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

    // Lettura del file menù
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

    // -- INIZIALIZZAZIONE RISORSE IPC --
    if(!inizializza_risorse_ipc()) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP("Tutte le risorse IPC sono state inizializzate!");

    // -- CREAZIONE PROCESSI UTENTE E OPERATORE --
    // Creazione processi OPERATORE
    if(!inizializza_operatori(NOF_WORKERS)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli OPERATORI siano stati inizializzati
    switch(sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP("Tutti gli OPERATORI sono stati inizializzati correttamente!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tuti gli OPERATORI, timeout raggiunto!");
            exit(EXIT_FAILURE);
            break;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo OPERATORI!");
            exit(EXIT_FAILURE);
    }

    // Creazione processi UTENTE
    if(!inizializza_utenti(NOF_USERS)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli UTENTI siano stati inizializzati
    switch(sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP("Tutti gli UTENTI sono stati inizializzati correttamente!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti gli UTENTI, timeout raggiunto!");
            exit(EXIT_FAILURE);
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo UTENTI!");
            exit(EXIT_FAILURE);
    }

    // -- INIZIO SIMULAZIONE --
    LOG_RSP("Inizio simulazione!");

    // inizializza_file_output("output/statistiche.txt");
    // inizializza_file_output_csv("output/statistiche_giornaliere.csv");
    
    // Lancio simulazione
    if(!simulazione_mensa()) {
        exit(EXIT_FAILURE);
    }

    // -- SALVATAGGIO STATISTICHE --
    // Stampa statistiche finali
    // Statistiche stat_finale;
    // if(shmem_read(&stat_finale, 1, sizeof(Statistiche), &shmem_stat) == SHM_SUCCESS) {
    //     stampa_statistiche_finali(&stat_finale, SIM_DURATION);
    //     salva_statistiche_finali_txt("output/statistiche.txt", &stat_finale, SIM_DURATION);
    //     salva_statistiche_finali_csv("output/statistiche_finali.csv", &stat_finale, SIM_DURATION);
    // }

    // -- FINE SIMULAZIONE --
    // Impostazione dello stato in memoria condivisa
    if(shmem_write(&(int){SIM_STATUS_END_SIM}, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile scrivere nella memoria condivisa dello stato della simulazione!");
        exit(EXIT_FAILURE);
    }

    // Impostazione semaforo controllo OPERATORI per verifica terminazione
    if(sem_set_value(id_sem_ctrl_operatori, 0, NOF_WORKERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo controllo OPERATORI!");
        exit(EXIT_FAILURE);
    }

    // Invio del segnale fine simulazione ai soli OPERATORI
    sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS);

    // Controllo terminazione processi OPERATORE
    switch(sem_wait_zero(id_sem_ctrl_operatori, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP("Tutti gli OPERATORI sono stati terminati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati terminati tutti gli OPERATORI, timeout raggiunto!");
            exit(EXIT_FAILURE);
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo OPERATORI!");
            exit(EXIT_FAILURE);
    }

    // Impostazione semaforo controllo UTENTI per verifica terminazione
    if(sem_set_value(id_sem_ctrl_utenti, 0, NOF_USERS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Impossibile impostare il valore del semaforo controllo UTENTI!");
        exit(EXIT_FAILURE);
    }

    // Invio del segnale di fine simulazione ai soli UTENTI
    sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS);

    // Controllo terminazione processi UTENTE
    switch(sem_wait_zero(id_sem_ctrl_utenti, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP("Tutti gli UTENTI sono stati terminati!");
            break;
        case SEM_TIMEOUT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati terminati tutti gli UTENTI, timeout raggiunto!");
            exit(EXIT_FAILURE);
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile effettuare l'attesa sul semaforo controllo UTENTI!");
            perror("problema");
            exit(EXIT_FAILURE);
    }

    sleep_ns(50e6);

    return EXIT_SUCCESS;
}
