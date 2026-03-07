#include <utility.h>
#include <stazione_distribuzione.h>
#include <statistiche.h>
#include <sim_clock.h>

#include <ipc/shared_memory.h>
#include <ipc/semaphores.h>
#include <ipc/message_queue.h>

// --- MACRO ---
// Numero di parametri previsti nel file .conf
#define PARAMETER_NUM 26
// Percentuale utenti con ticket (80%)
#define PERCENT_USR_W_TICKET .8
// Nome file csv delle statistiche
#define NOME_CSV_STATISTICHE "./output/statistiche.csv"

// Limiti dei parametri
#define MIN_SIM_DURATION 1   // 1 giorno
#define MAX_SIM_DURATION 90  // 3 mesi

#define MIN_N_NANO_SECS 1000000         // Valore minimo per rimuovere interferenza overhead
#define MAX_N_NANO_SECS ((int64_t)60e9) // Valore massimo tempo ragionevole

#define MIN_OVERLOAD_THR 0
#define MAX_OVERLOAD_THR 500

#define MIN_WORKERS NUM_STAZIONI_DISTRIBUZIONE
#define MAX_WORKERS 50

#define MIN_PAUSE 0
#define MAX_PAUSE 10

#define MIN_USERS 1
#define MAX_USERS 250

#define MIN_X_USERS_PER_GROUP 2
#define MAX_X_USERS_PER_GROUP 10

#define NO_GROUPS 0
#define MAX_GROUPS (MAX_USERS / MIN_X_USERS_PER_GROUP)

#define MIN_TABLE_SEATS 10
#define MAX_TABLE_SEATS 500

#define MIN_AVG_TIME 5    // 5 secondi
#define MAX_AVG_TIME 1200 // 20 minuti

#define MIN_AVG_REFILL 1   // refill 1 porzione
#define MAX_AVG_REFILL 100 // refill 100 porzioni

#define MIN_PORZIONI 1
#define MAX_PORZIONI 1000

#define MIN_SEATS_PER_STATION 1
#define MAX_SEATS_PER_STATION 20

#define MIN_PRICE 0.01
#define MAX_PRICE 50.0

#define MIN_DISCOUNT 5
#define MAX_DISCOUNT 50


// Ora di inizio lavoro operatori
#define CLK_START_DAY_HH 11
#define CLK_START_DAY_MM 30
// Ora di apertura della mensa
#define CLK_OPEN_HH 12
#define CLK_OPEN_MM  0
// Ora di chiusura della mensa
#define CLK_CLOSE_HH 14
#define CLK_CLOSE_MM  0
// Ora di fine lavoro operatori
#define CLK_END_DAY_HH 14
#define CLK_END_DAY_MM 30
// Range orario refill
#define CLK_REFILL_START_HH 12
#define CLK_REFILL_START_MM 10
#define CLK_REFILL_END_HH   13
#define CLK_REFILL_END_MM   50
#define CLK_REFILL_STEP_MM  10

// Flag per stato simulazione
#define AVVISA_OPERATORI 01
#define AVVISA_UTENTI    02
#define AVVISA_TERMINALI 04



// --- GLOBALI ---
// Parametri della simulazione
static int SIM_DURATION = -1;
static int64_t N_NANO_SECS = -1;
static int OVERLOAD_THRESHOLD = -1;

static int MAX_USERS_PER_GROUP = -1;

static int NOF_WORKERS = -1;
static int NOF_USERS = -1;
static int NOF_WK_SEATS_PRIMI = -1;
static int NOF_WK_SEATS_SECONDI = -1;
static int NOF_WK_SEATS_COFFEE = -1;
static int NOF_WK_SEATS_CASSA = -1;
static int NOF_TABLE_SEATS = -1;
static int NOF_PAUSE = -1;

static int AVG_SRVC_PRIMI = -1;
static int AVG_SRVC_SECONDI = -1;
static int AVG_SRVC_COFFEE = -1;
static int AVG_SRVC_CASSA = -1;

static int AVG_REFILL_TIME = -1;
static int AVG_REFILL_PRIMI = -1;
static int MAX_PORZIONI_PRIMI = -1;
static int AVG_REFILL_SECONDI = -1;
static int MAX_PORZIONI_SECONDI = -1;

static double PRICE_PRIMI = -1;
static double PRICE_SECONDI = -1;
static double PRICE_COFFEE = -1;

static int AVG_SRVC_TICKET = -1;

static double DISCOUNT_PERCENT = -1;

// Array delle stazioni di distribuzione
static Stazione stazioni[NUM_STAZIONI_DISTRIBUZIONE];

// Path del file per la generazione della chiave
static char *ftok_file_path = NULL;

// Struttura gestione statistiche
static Statistiche stat;

// Process group id dei processi figli (DEVE ESSERE INIZIALIZZATO a 0!)
static pid_t pgid_figli = 0;

// Array assegnazioni operatori
static TipoStazione *assegnazioni = NULL;

// Numero totale gruppi di utenti nella simulazione
static int num_gruppi_utenti = 0;

// --- RISORSE ipc ---
// Segmenti di memoria condivisa
static shmem_seg shmem_stat          = EMPTY_SHMEM_SEG;
static shmem_seg shmem_stazioni      = EMPTY_SHMEM_SEG;
static shmem_seg shmem_par_aux       = EMPTY_SHMEM_SEG;
static shmem_seg shmem_sim_status    = EMPTY_SHMEM_SEG;

// Semafori
static int id_sem_stdout                                      = -1;
static int id_sem_sim_status                                  = -1;
static int id_sem_ctrl_operatori                              = -1;
static int id_sem_ctrl_utenti                                 = -1;
static int id_sem_ctrl_terminali                              = -1;
static int id_sem_ticket_utenti                               = -1;
static int id_sem_tavoli                                      = -1;
static int id_sem_count_wt_operatori                          = -1;
static int id_sem_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
static int id_sem_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};
static int id_sem_mutex_groups                                = -1;
static int id_sem_wait_groups                                 = -1;
static int id_sem_count_groups                                = -1;

// Code di messaggi
static int id_mqueue_comm_resp                                   = -1;
static int id_mqueue_ticket_utenti                               = -1;
static int id_mqueue_tavoli                                      = -1;
static int id_mqueue_seats_operatori[NUM_STAZIONI_DISTRIBUZIONE] = {-1, -1, -1, -1};
static int id_mqueue_srvc_utenti[NUM_STAZIONI_DISTRIBUZIONE]     = {-1, -1, -1, -1};
static int id_mqueue_assign_operatori                            = -1;

// --- FUNZIONI ---
// Handler dei segnali del responsabile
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
        default:
            str_sig = "(NULL)";
    }

    LOG_ERROR("RESPONSABILE MENSA", "Intercettato %s. Terminazione simulazione e rilascio risorse ipc!", str_sig);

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
     * p_count e' necessario per contare quanti parametri sono stati settati,
     * per controllo validita'.
    */
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", p_name);
        return 0;
    }

    *p = value;
    (*p_count)++;

    return 1;
}

// Imposta il valore di un parametro ad un valore reale
int set_parametro_double(double *p, double value, const char *p_name, size_t *p_count) {
    /**
     * p_count e' necessario per contare quanti parametri sono stati settati,
     * per controllo validita'.
    */
    if(*p != -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", p_name);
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

        // Linea vuota
        if(!parameter) {
            continue;
        }

        // Commenti
        if(parameter[0] == ';' || parameter[0] == '#') {
            continue;
        } else if(commento && commento[0] != ';' && commento[0] != '#') {
            LOG_ERROR("RESPONSABILE MENSA", "Rilevata una stringa non commentata dopo il valore del parametro <%s>!", parameter);
            return 0;
        }

        // Linea mal formattata
        if(!str_value) {
            LOG_ERROR("RESPONSABILE MENSA", "Linea '%s' mal formattata!", line);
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
            if(N_NANO_SECS != -1) {
                LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> gia' inizializzato!", parameter);
                return 0;
            }

            N_NANO_SECS = (int64_t)value;
            parameter_count++;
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
        } else if(strequals(parameter, "AVG_SRVC_TICKET")) {
            if(!set_parametro_int(&AVG_SRVC_TICKET, (int)value, parameter, &parameter_count)) {
                return 0;
            }
        } else if(strequals(parameter, "DISCOUNT_PERCENT")) {
            if(!set_parametro_double(&DISCOUNT_PERCENT, value, parameter, &parameter_count)) {
                return 0;
            }
        } else {
            LOG_ERROR("RESPONSABILE MENSA", "Parametro <%s> non identificato!", parameter);
            return 0;
        }
    }

    // Controllo che tutti i parametri necessari siano stati inizializzati
    if(parameter_count != PARAMETER_NUM) {
        LOG_ERROR("RESPONSABILE MENSA", "Non sono stati inizializzati tutti i parametri!");
        return 0;
    }

    return 1;
}

// Controlla che il valore dei parametri letti sia corretto
int controllo_parametri(void) {
    // Controllo sulla durata della simulazione
    if(SIM_DURATION < MIN_SIM_DURATION || SIM_DURATION > MAX_SIM_DURATION) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro SIM_DURATION = [%d, %d]!", MIN_SIM_DURATION, MAX_SIM_DURATION);
        return 0;
    }

    // Controllo sul numero di durata (ns) dei minuti
    if(N_NANO_SECS < MIN_N_NANO_SECS || N_NANO_SECS > MAX_N_NANO_SECS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro N_NANO_SECS = [%.0e, %.0e]!", (double)MIN_N_NANO_SECS, (double)MAX_N_NANO_SECS);
        return 0;
    }

    // Controllo sul valore di soglia degli utenti in attesa
    if(OVERLOAD_THRESHOLD < MIN_OVERLOAD_THR || OVERLOAD_THRESHOLD > MAX_OVERLOAD_THR) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro OVERLOAD_THRESHOLD = [%d, %d]!", MIN_OVERLOAD_THR, MAX_OVERLOAD_THR);
        return 0;
    }

    // Controllo sul valore di numero utenti massimo per gruppo
    if(MAX_USERS_PER_GROUP != NO_GROUPS && (MAX_USERS_PER_GROUP < MIN_X_USERS_PER_GROUP || MAX_USERS_PER_GROUP > MAX_X_USERS_PER_GROUP)) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro MAX_USERS_PER_GROUP = %d, [%d, %d]!", NO_GROUPS, MIN_X_USERS_PER_GROUP, MAX_X_USERS_PER_GROUP);
        return 0;
    }

    //Controllo sul numero minimo di lavoratori
    if(NOF_WORKERS < MIN_WORKERS || NOF_WORKERS > MAX_WORKERS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_WORKERS = [%d, %d]!", MIN_WORKERS, MAX_WORKERS);
        return 0;
    }

    //Controllo sul numero minimo di utenti
    if(NOF_USERS < MIN_USERS || NOF_USERS > MAX_USERS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_USERS = [%d, %d]!", MIN_USERS, MAX_USERS);
        return 0;
    }

    // Controllo sul numero di posti di lavoro per gli operatori
    if(NOF_WK_SEATS_PRIMI < MIN_SEATS_PER_STATION || NOF_WK_SEATS_PRIMI > MAX_SEATS_PER_STATION) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_WK_SEATS_PRIMI = [%d, %d]!", MIN_SEATS_PER_STATION, MAX_SEATS_PER_STATION);
        return 0;
    }
    if(NOF_WK_SEATS_SECONDI < MIN_SEATS_PER_STATION || NOF_WK_SEATS_SECONDI > MAX_SEATS_PER_STATION) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_WK_SEATS_SECONDI = [%d, %d]!", MIN_SEATS_PER_STATION, MAX_SEATS_PER_STATION);
        return 0;
    }
    if(NOF_WK_SEATS_COFFEE < MIN_SEATS_PER_STATION || NOF_WK_SEATS_COFFEE > MAX_SEATS_PER_STATION) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_WK_SEATS_COFFEE = [%d, %d]!", MIN_SEATS_PER_STATION, MAX_SEATS_PER_STATION);
        return 0;
    }
    if(NOF_WK_SEATS_CASSA < MIN_SEATS_PER_STATION || NOF_WK_SEATS_CASSA > MAX_SEATS_PER_STATION) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_WK_SEATS_CASSA = [%d, %d]!", MIN_SEATS_PER_STATION, MAX_SEATS_PER_STATION);
        return 0;
    }

    // Controllo valore numero di tavoli
    if(NOF_TABLE_SEATS < MIN_TABLE_SEATS || NOF_TABLE_SEATS > MAX_TABLE_SEATS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_TABLE_SEATS = [%d, %d]!", MIN_TABLE_SEATS, MAX_TABLE_SEATS);
        return 0;
    }

    // Controllo del valore di pause giornaliere
    if(NOF_PAUSE < MIN_PAUSE || NOF_PAUSE > MAX_PAUSE) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro NOF_PAUSE = [%d, %d]!", MIN_PAUSE, MAX_PAUSE);
        return 0;
    }

    // Controllo dei valori medi per tipologia servizio
    if(AVG_SRVC_PRIMI < MIN_AVG_TIME || AVG_SRVC_PRIMI > MAX_AVG_TIME) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_SRVC_PRIMI = [%d, %d]!", MIN_AVG_TIME, MAX_AVG_TIME);
        return 0;
    }
    if(AVG_SRVC_SECONDI < MIN_AVG_TIME || AVG_SRVC_SECONDI > MAX_AVG_TIME) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_SRVC_SECONDI = [%d, %d]!", MIN_AVG_TIME, MAX_AVG_TIME);
        return 0;
    }
    if(AVG_SRVC_COFFEE < MIN_AVG_TIME || AVG_SRVC_COFFEE > MAX_AVG_TIME) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_SRVC_COFFEE = [%d, %d]!", MIN_AVG_TIME, MAX_AVG_TIME);
        return 0;
    }
    if(AVG_SRVC_CASSA < MIN_AVG_TIME || AVG_SRVC_CASSA > MAX_AVG_TIME) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_SRVC_CASSA = [%d, %d]!", MIN_AVG_TIME, MAX_AVG_TIME);
        return 0;
    }

    // Controllo valore medio tempo di rifornimento
    if(AVG_REFILL_TIME < MIN_AVG_TIME || AVG_REFILL_TIME > MAX_AVG_TIME) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_REFILL_TIME = [%d, %d]!", MIN_AVG_TIME, MAX_AVG_TIME);
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero primi
    if(MAX_PORZIONI_PRIMI < MIN_PORZIONI || MAX_PORZIONI_PRIMI > MAX_PORZIONI) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro MAX_PORZIONI_PRIMI = [%d, %d]!", MIN_PORZIONI, MAX_PORZIONI);
        return 0;
    }
    if(AVG_REFILL_PRIMI < MIN_AVG_REFILL || AVG_REFILL_PRIMI > MAX_AVG_REFILL) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_REFILL_PRIMI = [%d, %d]!", MIN_AVG_REFILL, MAX_AVG_REFILL);
        return 0;
    }

    // Controllo valori di rifornimento periodico e numero massimo rifornimento giornaliero secondi
    if(MAX_PORZIONI_SECONDI < MIN_PORZIONI || MAX_PORZIONI_SECONDI > MAX_PORZIONI) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro MAX_PORZIONI_SECONDI = [%d, %d]!", MIN_PORZIONI, MAX_PORZIONI);
        return 0;
    }
    if(AVG_REFILL_SECONDI < MIN_AVG_REFILL || AVG_REFILL_SECONDI > MAX_AVG_REFILL) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_REFILL_SECONDI = [%d, %d]!", MIN_AVG_REFILL, MAX_AVG_REFILL);
        return 0;
    }

    // Controllo valori dei prezzi
    if(PRICE_PRIMI < MIN_PRICE || PRICE_PRIMI > MAX_PRICE) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro PRICE_PRIMI = [%.2f, %.2f]!", MIN_PRICE, MAX_PRICE);
        return 0;
    }
    if(PRICE_SECONDI < MIN_PRICE || PRICE_SECONDI > MAX_PRICE) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro PRICE_SECONDI = [%.2f, %.2f]!", MIN_PRICE, MAX_PRICE);
        return 0;
    }
    if(PRICE_COFFEE < MIN_PRICE || PRICE_COFFEE > MAX_PRICE) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro PRICE_COFFEE = [%.2f, %.2f]!", MIN_PRICE, MAX_PRICE);
        return 0;
    }

    // Controllo tempo medio validazione biglietto
    if(AVG_SRVC_TICKET < MIN_AVG_TIME || AVG_SRVC_TICKET > MAX_AVG_TIME) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro AVG_SRVC_TICKET = [%d, %d]!", MIN_AVG_TIME, MAX_AVG_TIME);
        return 0;
    }

    // Controllo sconto utenti con ticket
    if(DISCOUNT_PERCENT < MIN_DISCOUNT || DISCOUNT_PERCENT > MAX_DISCOUNT) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore, valore parametro DISCOUNT_PERCENT = [%d, %d]!", MIN_DISCOUNT, MAX_DISCOUNT);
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
                        LOG_ERROR("RESPONSABILE MENSA", "Numero massimo di caffe' raggiunto!");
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
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di primi deve essere pari o superiore a %d!", MIN_DISHES_PRIMI_SECONDI);
        return 0;
    }
    if(stazioni[TS_SECONDI].num_piatti < MIN_DISHES_PRIMI_SECONDI) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di secondi deve essere pari o superiore a %d!", MIN_DISHES_PRIMI_SECONDI);
        return 0;
    }
    if(stazioni[TS_CAFFE].num_piatti < MIN_DISHES_DOLCI) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di dolci deve essere pari o superiore a %d!", MIN_DISHES_DOLCI);
        return 0;
    }
    if(stazioni[TS_CAFFE].num_piatti < MIN_DISHES_CAFFE) {
        LOG_ERROR("RESPONSABILE MENSA", "Il numero di caffe' deve essere pari o superiore a %d!", MIN_DISHES_CAFFE);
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

    // Impostazione quantita' infinita dolci/caffe'
    for(int k = 0; k < stazioni[TS_CAFFE].num_piatti ; k++) {
        stazioni[TS_CAFFE].quant[k] = QT_INFINITA_PIATTI;
    }

    stazioni[TS_CASSA].tempo_medio_servizio = AVG_SRVC_CASSA;
    stazioni[TS_CASSA].posti_lavoro_totali = NOF_WK_SEATS_CASSA;
    stazioni[TS_CASSA].prezzi[TS_PRIMI] = PRICE_PRIMI;
    stazioni[TS_CASSA].prezzi[TS_SECONDI] = PRICE_SECONDI;
    stazioni[TS_CASSA].prezzi[TS_CAFFE] = PRICE_COFFEE;
}

// Inizializza tutte le risorse ipc necessarie (semafori, code di messaggi, segmenti di memoria condivisa)
int inizializza_risorse_ipc(void) {
    // Segmenti di memoria condivisa
    if(shmem_create(1, sizeof(Statistiche), ftok_file_path, KEY_SHMEM_STATISTICHE, &shmem_stat) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa statistiche!");
        return 0;
    }

    if(shmem_create(NUM_STAZIONI_DISTRIBUZIONE, sizeof(Stazione), ftok_file_path, KEY_SHMEM_STAZIONI, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa stazioni!");
        return 0;
    }
    inizializza_stazioni();
    if(shmem_write(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stazioni!");
        return 0;
    }

    if(shmem_create(1, sizeof(AuxParams), ftok_file_path, KEY_SHMEM_PARAMETRI_AUSILIARI, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa parametri ausiliari!");
        return 0;
    }
    AuxParams aux = {
        .n_nano_secs = (uint64_t)N_NANO_SECS,
        .avg_srvc_ticket = AVG_SRVC_TICKET,
        .discount_percent = DISCOUNT_PERCENT,
        .nof_pause = NOF_PAUSE
    };
    if(shmem_write(&aux, &shmem_par_aux) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa parametri ausiliari!");
        return 0;
    }

    if(shmem_create(1, sizeof(int), ftok_file_path, KEY_SHMEM_STATO_SIMULAZIONE, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione memoria condivisa stato simulazione!");
        return 0;
    }
    if(shmem_write(&(int){SIM_STATUS_INIT_RESPONSABILE}, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stato simulazione!");
        return 0;
    }

    // Semafori
    id_sem_stdout = sem_create(1, ftok_file_path, KEY_SEM_STDOUT);
    if(id_sem_stdout == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo stdout!");
        return 0;
    }
    if(sem_set_value(id_sem_stdout, 0, 1) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo stdout!");
        return 0;
    }

    id_sem_sim_status = sem_create(NUM_TIPO_PROCESSI, ftok_file_path, KEY_SEM_STATO_SIMULAZIONE);
    if(id_sem_sim_status == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo stato simulazione!");
        return 0;
    }

    id_sem_ctrl_operatori = sem_create(1, ftok_file_path, KEY_SEM_CTRL_OPERATORI);
    if(id_sem_ctrl_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo operatori!");
        return 0;
    }

    id_sem_ctrl_utenti = sem_create(1, ftok_file_path, KEY_SEM_CTRL_UTENTI);
    if(id_sem_ctrl_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo utenti!");
        return 0;
    }

    id_sem_ctrl_terminali = sem_create(1, ftok_file_path, KEY_SEM_CTRL_TERMINALI);
    if(id_sem_ctrl_terminali == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo controllo terminali!");
        return 0;
    }

    id_sem_ticket_utenti = sem_create(1, ftok_file_path, KEY_SEM_TICKET_UTENTI);
    if(id_sem_ticket_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo timbratrice!");
        return 0;
    }

    id_sem_tavoli = sem_create(1, ftok_file_path, KEY_SEM_TAVOLI);
    if(id_sem_tavoli == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo tavoli!");
        return 0;
    }

    id_sem_count_wt_operatori = sem_create(NUM_STAZIONI_DISTRIBUZIONE, ftok_file_path, KEY_SEM_COUNT_OPERATORI_ATTESA);
    if(id_sem_count_wt_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo conteggio operatori in attesa!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        int n_sem;
        char key_opr, key_usr;

        switch(s) {
            case TS_PRIMI:
                n_sem = NOF_WK_SEATS_PRIMI;
                key_opr = KEY_SEM_SEATS_OPERATORI_PRIMI;
                key_usr = KEY_SEM_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                n_sem = NOF_WK_SEATS_SECONDI;
                key_opr = KEY_SEM_SEATS_OPERATORI_SECONDI;
                key_usr = KEY_SEM_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                n_sem = NOF_WK_SEATS_COFFEE;
                key_opr = KEY_SEM_SEATS_OPERATORI_CAFFE;
                key_usr = KEY_SEM_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                n_sem = NOF_WK_SEATS_CASSA;
                key_opr = KEY_SEM_SEATS_OPERATORI_CASSA;
                key_usr = KEY_SEM_SRVC_UTENTI_CASSA;
                break;
            default:
                LOG_ERROR("RESPONSABILE MENSA", "Chiave ipc stazione %s non valida!", STAZIONE_TO_STR(s));
                return 0;
        }

        id_sem_seats_operatori[s] = sem_create(n_sem, ftok_file_path, key_opr);
        if(id_sem_seats_operatori[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_sem_srvc_utenti[s] = sem_create(n_sem, ftok_file_path, key_usr);
        if(id_sem_srvc_utenti[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_sem_mutex_groups = sem_create(MAX_GROUPS, ftok_file_path, KEY_SEM_MUTEX_GRUPPI);
    if(id_sem_mutex_groups == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo mutex gruppi utenti!");
        return 0;
    }

    id_sem_wait_groups = sem_create(MAX_GROUPS, ftok_file_path, KEY_SEM_ATTESA_GRUPPI);
    if(id_sem_wait_groups == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo attesa gruppi utenti!");
        return 0;
    }

    id_sem_count_groups = sem_create(MAX_GROUPS, ftok_file_path, KEY_SEM_COUNT_GRUPPI);
    if(id_sem_count_groups == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione semaforo conteggio gruppi utenti!");
        return 0;
    }

    // -- CODE DI MESSAGGI --
    id_mqueue_comm_resp = mqueue_create(ftok_file_path, KEY_MQUEUE_COMUNICAZIONI_RESP);
    if(id_mqueue_comm_resp == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi comunicazioni responsabile!");
        return 0;
    }

    id_mqueue_ticket_utenti = mqueue_create(ftok_file_path, KEY_MQUEUE_TICKET_UTENTI);
    if(id_mqueue_ticket_utenti == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi timbratrice!");
        return 0;
    }

    id_mqueue_tavoli = mqueue_create(ftok_file_path, KEY_MQUEUE_TAVOLI);
    if(id_mqueue_tavoli == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi tavoli!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        char key_opr;
        char key_usr;

        switch(s) {
            case TS_PRIMI:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_PRIMI;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_PRIMI;
                break;
            case TS_SECONDI:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_SECONDI;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_SECONDI;
                break;
            case TS_CAFFE:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_CAFFE;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_CAFFE;
                break;
            case TS_CASSA:
                key_opr = KEY_MQUEUE_SEATS_OPERATORI_CASSA;
                key_usr = KEY_MQUEUE_SRVC_UTENTI_CASSA;
                break;
            default:
                LOG_ERROR("RESPONSABILE MENSA", "Chiave ipc stazione %s non valida!", STAZIONE_TO_STR(s));
                return 0;
        }

        id_mqueue_seats_operatori[s] = mqueue_create(ftok_file_path, key_opr);
        if(id_mqueue_seats_operatori[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        id_mqueue_srvc_utenti[s] = mqueue_create(ftok_file_path, key_usr);
        if(id_mqueue_srvc_utenti[s] == -1) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    id_mqueue_assign_operatori = mqueue_create(ftok_file_path, KEY_MQUEUE_ASSEGNAZIONE_OPERATORI);
    if(id_mqueue_assign_operatori == -1) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore creazione coda messaggi assegnazioni operatori!");
        return 0;
    }

    return 1;
}

// Funzione che libera tutte le risorse allocate e uccide i processi operatore e utenti
void libera_risorse_ipc(void) {
    // Invio segnale kill a operatore e utente (evita di lasciare processi zombi)
    kill(-pgid_figli, SIGTERM);

    // Rilascio allocazioni sull'heap
    if(assegnazioni) {
        free(assegnazioni);
    }

    // Rilascio risorse ipc
    // -- SEGMENTI DI MEMORIA CONDIVISA --
    shmem_destroy(&shmem_stat);
    shmem_destroy(&shmem_stazioni);
    shmem_destroy(&shmem_par_aux);
    shmem_destroy(&shmem_sim_status);

    // -- SEMAFORI --
    sem_destroy(id_sem_stdout); id_sem_stdout = -1; // IMPORTANTE!!!
    sem_destroy(id_sem_sim_status);
    sem_destroy(id_sem_ctrl_operatori);
    sem_destroy(id_sem_ctrl_utenti);
    sem_destroy(id_sem_ctrl_terminali);
    sem_destroy(id_sem_ticket_utenti);
    sem_destroy(id_sem_tavoli);
    sem_destroy(id_sem_count_wt_operatori);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        sem_destroy(id_sem_seats_operatori[s]);
        sem_destroy(id_sem_srvc_utenti[s]);
    }

    sem_destroy(id_sem_mutex_groups);
    sem_destroy(id_sem_wait_groups);
    sem_destroy(id_sem_count_groups);

    // -- CODE DI MESSAGGI --
    mqueue_destroy(id_mqueue_comm_resp);
    mqueue_destroy(id_mqueue_ticket_utenti);
    mqueue_destroy(id_mqueue_tavoli);

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        mqueue_destroy(id_mqueue_seats_operatori[s]);
        mqueue_destroy(id_mqueue_srvc_utenti[s]);
    }

    mqueue_destroy(id_mqueue_assign_operatori);

    LOG_RSP(id_sem_stdout, "Tutte le risorse ipc sono state distrutte!");
}

// Inizializza l'array delle assegnazioni
void inizializza_array_assegnazioni(int nof_workers) {
    // Assegnazione numero minimo di lavoratori per coprire tutte le postazioni
    int offset = 0;
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        assegnazioni[offset] = s;
        offset++;
    }

    int restanti = nof_workers - MIN_WORKERS;

    // Assegnazione lavoratori restanti in base alla priorita'
    double prior[NUM_STAZIONI_DISTRIBUZIONE] = {
        AVG_SRVC_PRIMI, AVG_SRVC_SECONDI, AVG_SRVC_COFFEE, AVG_SRVC_CASSA
    };
    double somma_prior = 0;
    for(int i = 0; i < NUM_STAZIONI_DISTRIBUZIONE; i++) {
        somma_prior += prior[i];
    }

    // Assegna proporzionalmente gli operatori.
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

    // Assegna operatori rimanenti tenendo conto degli scarti delle divisioni precedenti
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

// Mescola l'array delle assegnazioni e assegna gli operatori
int assegna_operatori(int nof_workers) {
    OSPRequest request = {
        .type = OSP_TYP_ASSIGN_OPR,
        .client = getpid(),
        .payload = TS_NESSUNA
    };
    OSPResponse response;

    // Mescola l'array
    for(int i = nof_workers - 1; i > 0; i--) {
        int random_index = rand() % (i + 1);
        
        TipoStazione tmp = assegnazioni[i];
        assegnazioni[i] = assegnazioni[random_index];
        assegnazioni[random_index] = tmp;
    }

    // Comunica agli operatori le assegnazioni
    for(int i = 0; i < nof_workers; i++) {
        request.payload = assegnazioni[i];

        if(mqueue_send(id_mqueue_assign_operatori, request.type, &request, sizeof(request)) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda assegnazioni operatori!");
            return 0;
        }

        if(mqueue_receive(id_mqueue_assign_operatori, getpid(), &response, sizeof(response)) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore ricezione messaggi coda assegnazioni operatori!");
            return 0;
        }

        // Per DEBUG
        if(response.status_code == OSP_CODE_ERROR) {
            LOG_ERROR("RESPONSABILE MENSA", "Operatore %d ricevuto NESSUNA. In array: %s", response.server, STAZIONE_TO_STR(assegnazioni[i]));
            return 0;
        }
    }

    return 1;
}

// Crea un array di N identificatori per assegnare N utenti ai gruppi
int inizializza_gruppi_utenti(int nof_users, int groups[]) {
    // Se i gruppi sono disabilitati, assegna tutti come singoli
    if(MAX_USERS_PER_GROUP == NO_GROUPS || num_gruppi_utenti >= MAX_GROUPS) {
        for(int i = 0; i < nof_users; i++) {
            groups[i] = NO_GROUPS;
        }
        return 1;
    }

    int max_gruppi = nof_users / MIN_X_USERS_PER_GROUP;

    int nuovi_gruppi = (rand() % max_gruppi) + 1;
    int remaining_users = nof_users;
    int user_idx = 0;

    while(remaining_users > 1 && nuovi_gruppi > 0) {
        // Determina dimensione del gruppo corrente
        int max_size = (remaining_users > MAX_USERS_PER_GROUP) ? MAX_USERS_PER_GROUP : remaining_users;
        int group_size = (rand() % (max_size - MIN_X_USERS_PER_GROUP + 1)) + MIN_X_USERS_PER_GROUP;

        // Impostazione semaforo mutex gruppi utenti
        if(sem_set_value(id_sem_mutex_groups, num_gruppi_utenti, 1) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo mutex gruppi utenti!");
            return 0;
        }

        // Impostazione numero membri del gruppo in memoria condivisa
        if(sem_set_value(id_sem_count_groups, num_gruppi_utenti, group_size) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo conteggio gruppi utenti!");
            return 0;
        }

        // Impostazione semaforo barriera attesa membri gruppo utenti
        if(sem_set_value(id_sem_wait_groups, num_gruppi_utenti, 0) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo attesa gruppi utenti!");
            return 0;
        }

        // Assegna gli utenti a questo gruppo
        for(int i = 0; i < group_size; i++) {
            if(i == 0) {
                // Primo utente = leader (valore negativo)
                groups[user_idx] = -(num_gruppi_utenti + 1);
            } else {
                // Altri membri (valore positivo)
                groups[user_idx] = num_gruppi_utenti + 1;
            }
            user_idx++;
        }

        remaining_users -= group_size;
        num_gruppi_utenti++;
        nuovi_gruppi--;
    }

    // Se ci sono utenti rimasti e non possiamo creare più gruppi, assegnali come singoli
    while(user_idx < nof_users) {
        groups[user_idx] = NO_GROUPS;  // utente singolo
        user_idx++;
    }

    // Mescola l'array
    for(int i = nof_users - 1; i > 0; i--) {
        int random_index = rand() % (i + 1);

        int tmp = groups[i];
        groups[i] = groups[random_index];
        groups[random_index] = tmp;
    }

    return 1;
}

// Effettua una fork() sul responsabile ed esegue il figlio con execve
int crea_sub_processo(const char *process, char *const *argv, pid_t *pgid) {
    pid_t pid = fork();
    switch(pid) {
        case -1:
            return 0;

        case 0:
            setpgid(pid, *pgid);
            execve(process, argv, NULL);
            _exit(EXIT_FAILURE); // Termina processo senza liberare le risorse IPC

        default:
            setpgid(pid, *pgid);

            if(*pgid == 0) {
                *pgid = pid;
            }
    }

    return 1;
}

// Crea i processi di tipo operatore
int inizializza_operatori(int nof_workers) {
    for(int i = 0; i < nof_workers; i++) {
        char *argv_operatore[ARG_COUNT_OPERATORE + 1] = {
            "operatore",
            ftok_file_path,
            NULL
        };

        if(!crea_sub_processo("./bin/operatore", argv_operatore, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare operatore!");
            return 0;
        }
    }

    return 1;
}

// Crea i processi di tipo utente
int inizializza_utenti(int nof_users) {
    char str_flag_ticket[MAX_LINE_LEN];
    char str_id_gruppo[MAX_LINE_LEN];

    int *groups = (int *)malloc(nof_users * sizeof(int));
    if(!groups) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore allocazione array gruppi utenti!");
        return 0;
    }

    if(!inizializza_gruppi_utenti(nof_users, groups)) {
        free(groups);
        return 0;
    }

    for(int i = 0; i < nof_users; i++) {
        snprintf(str_flag_ticket, MAX_LINE_LEN, "%d", i < nof_users * PERCENT_USR_W_TICKET ? 1 : 0);
        snprintf(str_id_gruppo, MAX_LINE_LEN, "%d", groups[i]);

        char *argv_utente[ARG_COUNT_UTENTE + 1] = {
            "utente",
            ftok_file_path,
            str_flag_ticket,
            str_id_gruppo,
            NULL
        };

        if(!crea_sub_processo("./bin/utente", argv_utente, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare utente!");
            free(groups);
            return 0;
        }
    }

    free(groups);

    return 1;
}

// Crea i processi di tipo terminale
int inizializza_terminali(char *const *labels, int n) {
    for(int k = 0; k < n; k++) {
        char *argv_terminale[ARG_COUNT_TERMINALE + 1] = {
            "terminale",
            ftok_file_path,
            labels[k],
            NULL
        };

        if(!crea_sub_processo("./bin/terminale", argv_terminale, &pgid_figli)) {
            LOG_ERROR("RESPONSABILE MENSA", "Impossibile inizializzare terminale!");
            return 0;
        }
    }

    return 1;
}

// Sblocca i processi figli dalla lock sul semaforo controllo stato simulazione
int segnala_processi_nuovo_stato(int flags) {
    if(flags & AVVISA_OPERATORI) {
        if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_OPERATORI, NOF_WORKERS) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo stato simulazione!");
            return 0;
        }
    }

    if(flags & AVVISA_UTENTI) {
        if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_UTENTI, NOF_USERS * 2) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo stato simulazione!");
            return 0;
        }
    }

    if(flags & AVVISA_TERMINALI) {
        if(sem_set_value(id_sem_sim_status, IDX_SEGNALA_TERMINALI, NUM_TERMINALI) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo stato simulazione!");
            return 0;
        }
    }

    return 1;
}

// Permette al responsabile di attendere che i processi figli abbiano terminato la fase
// di inizializzazione o la fase di terminazione.
int attendi_azione_processi(const char *processi, const char *azione, int id_sem_ctrl, int idx_status_term, int n) {
    // Impostazione semaforo di controllo per conteggio
    if(sem_set_value(id_sem_ctrl, 0, n) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo controllo %s!", processi);
        return 0;
    }

    if(strequals(azione, "terminati")) {
        int flag = 0;

        switch(idx_status_term) {
            case IDX_SEGNALA_UTENTI:
                flag = AVVISA_UTENTI;
                break;
            case IDX_SEGNALA_OPERATORI:
                flag = AVVISA_OPERATORI;
                break;
            case IDX_SEGNALA_TERMINALI:
                flag = AVVISA_TERMINALI;
                break;
            default:
                return 0;
        }

        if(!segnala_processi_nuovo_stato(flag)) {
            return 0;
        }
    }

    // Attesa azione dei processi figli
    switch(sem_wait_zero(id_sem_ctrl, 0, TIMEOUT_VALUE_SEM)) {
        case SEM_SUCCESS:
            LOG_RSP(id_sem_stdout, "Tutti i processi %s sono stati %s!", processi, azione);
            break;
        case SEM_INT_ERR:
            LOG_ERROR("RESPONSABILE MENSA", "Non sono stati %s tutti i processi %s, timeout raggiunto!", azione, processi);
            return 0;
        default:
            LOG_ERROR("RESPONSABILE MENSA", "Errore attesa semaforo controllo %s!", processi);
            return 0;
    }

    return 1;
}

// Rifornisce le scorte di primi e secondi
int refill_stazioni_primi_secondi(SimClock *clock) {
    // Legge i valori delle stazioni e blocca la memoria
    if(shmem_read_lock(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore lettura memoria condivisa stazioni!");
        return 0;
    }

    int refill_primi = 0;
    int refill_secondi = 0;
    uint64_t t_refill;

    // Refill stazione primi
    for(int k = 0; k < stazioni[TS_PRIMI].num_piatti; k++) {
        if(stazioni[TS_PRIMI].quant[k] < MAX_PORZIONI_PRIMI) {
            stazioni[TS_PRIMI].quant[k] += AVG_REFILL_PRIMI;
            refill_primi = 1;
        }
    }

    if(refill_primi) {
        t_refill = (uint64_t)genera_valore_intervallo_percent(AVG_REFILL_TIME, PERCENT_AVG_REFILL_TIME) * N_NANO_SECS / 60ULL;
        sleep_ns(t_refill);
    }

    // Refill stazione secondi
    for(int k = 0; k < stazioni[TS_SECONDI].num_piatti; k++) {
        if(stazioni[TS_SECONDI].quant[k] < MAX_PORZIONI_SECONDI) {
            stazioni[TS_SECONDI].quant[k] += AVG_REFILL_SECONDI;
            refill_secondi = 1;
        }
    }

    if(refill_secondi) {
        t_refill = (uint64_t)genera_valore_intervallo_percent(AVG_REFILL_TIME, PERCENT_AVG_REFILL_TIME) * N_NANO_SECS / 60ULL;
        sleep_ns(t_refill);
    }

    // Aggiorna le stazioni e rilascia la memoria
    if(shmem_write_release(stazioni, &shmem_stazioni) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stazioni!");
        return 0;
    }

    if(refill_primi || refill_secondi) {
        LOG_RSP(id_sem_stdout, "(%02d:%02d) Effettuato refill nelle stazioni primi-secondi!" , get_clock_hours(clock), get_clock_minutes(clock));
    }

    return 1;
}

// Funzione che gestisce le comunicazioni dirette al RESPONSABILE MENSA
int gestione_comunicazioni_in_entrata(void) {
    MCPRequest request;
    MCPResponse response;

    mqerr_t err = mqueue_receive_nowait(id_mqueue_comm_resp, -MCP_TYP_COMM_DISRD, &request, sizeof(request));

    if(err == MQUEUE_GENERIC_ERR) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore ricezione messaggi coda comunicazioni responsabile!");
        return 0;
    } else if(err == MQUEUE_EMPTY_ERR) {
        return 1;
    }

    // Lettura dello stato della simulazione
    int stato_simulazione;

    if(shmem_read(&stato_simulazione, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore lettura memoria condivisa stato simulazione!");
        return 0;
    }

    // Costruzione risposta
    response = (MCPResponse){
        .type = request.client,
        .server = getpid(),
        .status_code = MCP_CODE_SUCCESS,
    };

    // Filtraggio richiesta
    switch(request.type) {
        case MCP_TYP_PROC_INT:
            // Processo figlio interrotto inaspettatamente
            LOG_ERROR("RESPONSABILE MENSA", "Il processo figlio [%6d] si e' interrotto inaspettatamente! Terminazione simulazione e rilascio risorse ipc!", request.client);
            return 0;

        case MCP_TYP_NEW_USRS:
            // Richiesta creazione nuovi utenti
            if(NOF_USERS + request.payload > MAX_USERS) {
                response.status_code = MCP_CODE_REJECTED;
            } else if(!CHECK_SIM_STATUS_FOR_NEW_USRS(stato_simulazione)) {
                response.status_code = MCP_CODE_REJECTED;
            } else if(!inizializza_utenti(request.payload)) {
                response.status_code = MCP_CODE_ERROR;
            } else {
                if(!attendi_azione_processi("utenti", "inizializzati", id_sem_ctrl_utenti, -1, request.payload)) {
                    response.status_code = MCP_CODE_ERROR;
                } else {
                    NOF_USERS += request.payload;
                    LOG_RSP(id_sem_stdout, "Sono stati creati %ld nuovi utenti!", request.payload);

                    // Risveglia i nuovi utenti
                    if(!segnala_processi_nuovo_stato(AVVISA_UTENTI)) {
                        return 0;
                    }
                }
            }
            break;

        case MCP_TYP_COMM_DISRD:
            // Richiesta invio communication disorder
            if(!CHECK_SIM_STATUS_FOR_COMM_DISRD(stato_simulazione)) {
                response.status_code = MCP_CODE_REJECTED;
            } else {
                // Invio richiesta fasulla alla cassa
                SIPRequest fake_sip_request = {
                    .type = SIP_TYP_COMM_DISRD,
                    .client = request.client,
                    .payload = request.payload
                };

                // Invio richiesta fasulla a tutti gli operatori della cassa
                for(int i = 0; i < stazioni[TS_CASSA].posti_lavoro_totali; i++) {
                    if(mqueue_send(id_mqueue_srvc_utenti[TS_CASSA], fake_sip_request.type, &fake_sip_request, sizeof(fake_sip_request)) != MQUEUE_SUCCESS) {
                        LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda servizio utenti stazione cassa!");
                        response.status_code = MCP_CODE_ERROR;
                        break;
                    }
                }
            }
            break;

        default:
            break;
    }

    // Invio risposta al processo
    if(mqueue_send(id_mqueue_comm_resp, response.type, &response, sizeof(response)) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda comunicazioni responsabile!");
        return 0;
    }

    return (response.status_code != MCP_CODE_ERROR) ? 1 : 0;
}

// Conteggio e congedo utenti/operatori in attesa
int operazioni_chiusura_mensa(int *num_utenti_attesa) {
    *num_utenti_attesa = 0;

    // Costruzione richiesta SIP fasulla
    SIPRequest fake_request = {
        .type = SIP_TYP_INT_SRVC,
        .client = getpid(),
        .payload = 0,
    };

    // Fermo il terminale della timbratrice in modo che non accetti piu' utenti
    if(mqueue_send(id_mqueue_ticket_utenti, fake_request.type, &fake_request, sizeof(fake_request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda timbratrice!");
        return 0;
    }

    // Fermo il terminale dei tavoli in modo che non accetti piu' utenti
    if(mqueue_send(id_mqueue_tavoli, fake_request.type, &fake_request, sizeof(fake_request)) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda tavoli!");
        return 0;
    }

    // Fermo gli operatori in modo che non accettino piu' utenti alle stazioni
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        if(mqueue_broadcast(id_mqueue_srvc_utenti[s], fake_request.type, &fake_request, sizeof(fake_request), NOF_WORKERS) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // -- CONTEGGIO utenti --
    mqerr_t err;

    SIPRequest request;
    SIPResponse fake_response;

    // Conto gli utenti in attesa alla coda dei ticket
    do {
        err = mqueue_receive_nowait(id_mqueue_ticket_utenti, SIP_TYP_PROC_WAIT, &request, sizeof(request));

        switch(err) {
            case MQUEUE_SUCCESS:
                // Costruzione risposta fasulla
                fake_response = (SIPResponse){
                    .type = request.client,
                    .server = getpid(),
                    .status_code = SIP_CODE_STOP_WAIT,
                    .time_served = time_ns()
                };

                // Congedo l'utente
                if(mqueue_send(id_mqueue_ticket_utenti, fake_response.type, &fake_response, sizeof(fake_response)) != MQUEUE_SUCCESS) {
                    LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda timbratrice!");
                    return 0;
                }

                (*num_utenti_attesa)++;
                break;

            case MQUEUE_EMPTY_ERR:
                break;

            default:
                LOG_ERROR("RESPONSABILE MENSA", "Errore ricezione messaggi coda timbratrice!");
                return 0;
        }
    } while(err != MQUEUE_EMPTY_ERR);

    // Conto gli utenti in attesa ai tavoli
    do {
        err = mqueue_receive_nowait(id_mqueue_tavoli, SIP_TYP_PROC_WAIT, &request, sizeof(request));

        switch(err) {
            case MQUEUE_SUCCESS:
                // Costruzione risposta fasulla
                fake_response = (SIPResponse){
                    .type = request.client,
                    .server = getpid(),
                    .status_code = SIP_CODE_STOP_WAIT,
                    .time_served = time_ns()
                };

                // Congedo l'utente
                if(mqueue_send(id_mqueue_tavoli, fake_response.type, &fake_response, sizeof(fake_response)) != MQUEUE_SUCCESS) {
                    LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda tavoli!");
                    return 0;
                }

                (*num_utenti_attesa) += request.payload;
                break;

            case MQUEUE_EMPTY_ERR:
                break;

            default:
                LOG_ERROR("RESPONSABILE MENSA", "Errore ricezione messaggi coda tavoli!");
                return 0;
        }
    } while(err != MQUEUE_EMPTY_ERR);

    // Conto gli utenti in attesa alle stazioni primi, secondi, caffe' e cassa
    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        do {
            err = mqueue_receive_nowait(id_mqueue_srvc_utenti[s], -SIP_TYP_PROC_WAIT, &request, sizeof(request));

            switch(err) {
                case MQUEUE_SUCCESS:
                    if(request.type != SIP_TYP_PROC_WAIT && request.type != SIP_TYP_PROC_RETR) {
                        continue;
                    }

                    // Costruzione risposta fasulla
                    fake_response = (SIPResponse){
                        .type = request.client,
                        .server = getpid(),
                        .status_code = SIP_CODE_STOP_WAIT,
                        .time_served = time_ns()
                    };

                    // Congedo l'utente
                    if(mqueue_send(id_mqueue_srvc_utenti[s], fake_response.type, &fake_response, sizeof(fake_response)) != MQUEUE_SUCCESS) {
                        LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(s));
                        return 0;
                    }

                    (*num_utenti_attesa)++;
                    break;

                case MQUEUE_EMPTY_ERR:
                    break;

                default:
                    LOG_ERROR("RESPONSABILE MENSA", "Errore ricezione messaggi coda servizio utenti stazione %s!", STAZIONE_TO_STR(s));
                    return 0;
            }

        } while(err != MQUEUE_EMPTY_ERR);
    }

    // -- CONGEDO operatori --
    WNPMessage fake_message = {
        .type = WNP_TYP_INT_WAIT,
        .peer = getpid(),
        .payload = -1,
    };

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        if(mqueue_broadcast(id_mqueue_seats_operatori[s], fake_message.type, &fake_message, sizeof(fake_message), NOF_WORKERS) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore invio messaggi coda postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Funzione che resetta i valori dei semafori delle stazioni e dei tavoli
int resetta_ipc_nuovo_giorno(void) {
    // Semafori
    if(sem_set_all(id_sem_sim_status, NUM_TIPO_PROCESSI, 0) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo stato simulazione!");
        return 0;
    }

    if(sem_set_value(id_sem_ticket_utenti, 0, 1) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo timbratrice!");
        return 0;
    }

    if(sem_set_value(id_sem_tavoli, 0, NOF_TABLE_SEATS) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo tavoli!");
        return 0;
    }

    if(sem_set_all(id_sem_count_wt_operatori, NUM_STAZIONI_DISTRIBUZIONE, 0) != SEM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo conteggio operatori in attesa!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        if(sem_set_all(id_sem_seats_operatori[s], stazioni[s].posti_lavoro_totali, 1) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        if(sem_set_all(id_sem_srvc_utenti[s], stazioni[s].posti_lavoro_totali, 0) != SEM_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore impostazione semaforo servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    // Code di messaggi
    if(mqueue_flush(id_mqueue_comm_resp) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore svuotamento coda comunicazioni responsabile!");
        return 0;
    }

    if(mqueue_flush(id_mqueue_ticket_utenti) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore svuotamento coda timbratrice!");
        return 0;
    }

    if(mqueue_flush(id_mqueue_tavoli) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore svuotamento coda tavoli!");
        return 0;
    }

    if(mqueue_flush(id_mqueue_assign_operatori) != MQUEUE_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore svuotamento coda assegnazioni operatori!");
        return 0;
    }

    for(TipoStazione s = TS_PRIMI; s <= TS_CASSA; s++) {
        if(mqueue_flush(id_mqueue_seats_operatori[s]) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore svuotamento coda postazioni operatori stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }

        if(mqueue_flush(id_mqueue_srvc_utenti[s]) != MQUEUE_SUCCESS) {
            LOG_ERROR("RESPONSABILE MENSA", "Errore svuotamento coda servizio utenti stazione %s!", STAZIONE_TO_STR(s));
            return 0;
        }
    }

    return 1;
}

// Funzione per gestire la simulazione. Simula un orologio per scandire il tempo e invia segnali opportuni
int simulazione_mensa(void) {
    // Orologio simulazione
    SimClock clock = {.clock = 0, .day = 1, .n_nano_secs = (uint64_t)N_NANO_SECS};
    // Flag verifica sovraccarico
    int sovraccarico = 0;
    // Numero utenti in attesa alle code
    int num_utenti_attesa = 0;

    if(!inizializza_csv_statistiche(NOME_CSV_STATISTICHE)) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore inizializzazione file '%s'!", NOME_CSV_STATISTICHE);
        return 0;
    }

    do {
        if(compare_clock_time(&clock, 0, 0) == 0) {
            set_clock_time(&clock, CLK_START_DAY_HH, CLK_START_DAY_MM);
        }

        if(compare_clock_time(&clock, CLK_START_DAY_HH, CLK_START_DAY_MM) == 0) {
            // Inizio orario di lavoro degli operatori
            if(!resetta_ipc_nuovo_giorno()) {
                return 0;
            }
            sovraccarico = 0;

            if(shmem_write(&(int){SIM_STATUS_START_DAY}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Inizio giorno %d. Tutti gli operatori si rechino al lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock), clock.day);

            if(!segnala_processi_nuovo_stato(AVVISA_OPERATORI | AVVISA_UTENTI | AVVISA_TERMINALI)) {
                return 0;
            }

            if(!assegna_operatori(NOF_WORKERS)) {
                return 0;
            }

            // Primo refill della giornata
            if(!refill_stazioni_primi_secondi(&clock)) {
                return 0;
            }
        }

        if(compare_clock_time(&clock, CLK_OPEN_HH, CLK_OPEN_MM) == 0) {
            // Orario di apertura della mensa agli utenti
            if(shmem_write(&(int){SIM_STATUS_OPEN}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Apertura della mensa. Arrivano gli utenti!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!segnala_processi_nuovo_stato(AVVISA_OPERATORI | AVVISA_UTENTI | AVVISA_TERMINALI)) {
                return 0;
            }
        }

        if(compare_clock_time(&clock, CLK_CLOSE_HH, CLK_CLOSE_MM) == 0) {
            // Orario di chiusura della mensa agli utenti
            if(shmem_write(&(int){SIM_STATUS_CLOSE}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Chiusura della mensa. Tutti gli utenti sono pregati di lasciare la mensa!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!segnala_processi_nuovo_stato(AVVISA_OPERATORI | AVVISA_UTENTI | AVVISA_TERMINALI)) {
                return 0;
            }

            if(!operazioni_chiusura_mensa(&num_utenti_attesa)) {
                return 0;
            }

            // Controllo sovraccarico
            if(num_utenti_attesa > OVERLOAD_THRESHOLD) {
                sovraccarico = 1;
            }
        }

        if(compare_clock_time(&clock, CLK_END_DAY_HH, CLK_END_DAY_MM) == 0) {
            // Fine orario lavoro operatori
            if(shmem_write(&(int){SIM_STATUS_END_DAY}, &shmem_sim_status) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stato simulazione!");
                return 0;
            }

            LOG_RSP(id_sem_stdout, "(%02d:%02d) Tutti gli operatori lascino le postazioni di lavoro!", get_clock_hours(&clock), get_clock_minutes(&clock));

            if(!segnala_processi_nuovo_stato(AVVISA_OPERATORI | AVVISA_UTENTI | AVVISA_TERMINALI)) {
                return 0;
            }

            // Attesa tempo necessario a non far sovrapporre l'output nel terminale
            sleep_ns(50e6);

            // Manipolazione statistiche
            if(shmem_read_lock(&stat, &shmem_stat) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore lettura memoria condivisa statistiche!");
                return 0;
            }
            if(!operazioni_statistiche_fine_giornata(stdout, NOME_CSV_STATISTICHE, &stat, clock.day)) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore durante la manipolazione giornaliera delle statistiche!");
                return 0;
            }
            if(shmem_write_release(&stat, &shmem_stat) != SHM_SUCCESS) {
                LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa statistiche!");
                return 0;
            }

            if(sovraccarico) {
                break;
            }

            set_clock_time(&clock, 23, 59);
        }

        // Gestione refill stazioni primi e secondi
        if(in_range_clock_time(&clock, CLK_REFILL_STEP_MM, CLK_REFILL_START_HH, CLK_REFILL_START_MM, CLK_REFILL_END_HH, CLK_REFILL_END_MM)) {
            if(!refill_stazioni_primi_secondi(&clock)) {
                return 0;
            }
        }

        // Gestione comunicazioni dirette al RESPONSABILE
        if(!gestione_comunicazioni_in_entrata()) {
            return 0;
        }

        // Avanzamento orologio di un minuto simulato
        step_clock_time(&clock);
    } while(clock.day <= SIM_DURATION);

    if(!operazioni_statistiche_fine_simulazione(stdout, NOME_CSV_STATISTICHE, &stat, clock.day - (sovraccarico ? 0 : 1))) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore durante la manipolazione finale delle statistiche!");
        return 0;
    }

    // Stampa messaggio causa terminazione
    if(sovraccarico) {
        LOG_RSP(id_sem_stdout, "Fine simulazione causa SOVRACCARICO, numero utenti in attesa (%d) > soglia (%d)!", num_utenti_attesa, OVERLOAD_THRESHOLD);
    } else {
        LOG_RSP(id_sem_stdout, "Fine simulazione causa TIMEOUT, durata della simulazione %d giorni!", clock.day - 1);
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
    // Impostazione funzione di uscita (libera risorse ipc e uccide i processi utente e operatore)
    atexit(libera_risorse_ipc);

    // Impostazione handle dei segnali
    handle_signal(SIGINT, signal_handler);
    handle_signal(SIGTERM, signal_handler);
    handle_signal(SIGTSTP, signal_handler);
    handle_signal(SIGQUIT, signal_handler);
    handle_signal(SIGHUP, signal_handler);
    handle_signal(SIGPIPE, SIG_IGN);

    // Generazione del seed per numeri casuali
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
    LOG_RSP(id_sem_stdout, "File di configurazione aperto e parametri caricati correttamente!");

    // Lettura del file menu'
    if(!apertura_file(&file_menu, argv[3], "rt")) {
        exit(EXIT_FAILURE);
    }
    if(!leggi_menu(file_menu)) {
        exit(EXIT_FAILURE);
    }
    if(!chiusura_file(file_menu)) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP(id_sem_stdout, "File contenente il menu aperto e caricato correttamente!");

    // -- INIZIALIZZAZIONE RISORSE ipc --
    if(!inizializza_risorse_ipc()) {
        exit(EXIT_FAILURE);
    }
    LOG_RSP(id_sem_stdout, "Tutte le risorse ipc sono state inizializzate!");

    // -- CREAZIONE PROCESSI utente, operatore E terminale --
    // Creazione processi operatore
    if(!inizializza_operatori(NOF_WORKERS)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli operatori siano stati inizializzati
    if(!attendi_azione_processi("operatori", "inizializzati", id_sem_ctrl_operatori, -1, NOF_WORKERS)) {
        exit(EXIT_FAILURE);
    }

    // Creazione processi utente
    if(!inizializza_utenti(NOF_USERS)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti gli utenti siano stati inizializzati
    if(!attendi_azione_processi("utenti", "inizializzati", id_sem_ctrl_utenti, -1, NOF_USERS)) {
        exit(EXIT_FAILURE);
    }

    // Creazione processi terminale
    char *label_terminali[] = {TERM_LABEL_TICKET, TERM_LABEL_TABLES};
    if(!inizializza_terminali(label_terminali, NUM_TERMINALI)) {
        exit(EXIT_FAILURE);
    }
    // Controllo che tutti i terminali siano stati inizializzati
    if(!attendi_azione_processi("terminali", "inizializzati", id_sem_ctrl_terminali, -1, NUM_TERMINALI)) {
        exit(EXIT_FAILURE);
    }

    // -- INIZIO SIMULAZIONE --
    LOG_RSP(id_sem_stdout, "Inizio simulazione (1h di simulazione = %.0e secondi)!", 60LL * N_NANO_SECS / 1e9);

    assegnazioni = (TipoStazione *)malloc(NOF_WORKERS * sizeof(TipoStazione));
    if(!assegnazioni) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore allocazione array assegnazioni operatori!");
        exit(EXIT_FAILURE);
    }

    inizializza_array_assegnazioni(NOF_WORKERS);

    // Lancio simulazione
    if(!simulazione_mensa()) {
        exit(EXIT_FAILURE);
    }

    // -- FINE SIMULAZIONE --
    // Impostazione dello stato in memoria condivisa
    if(shmem_write(&(int){SIM_STATUS_END_SIM}, &shmem_sim_status) != SHM_SUCCESS) {
        LOG_ERROR("RESPONSABILE MENSA", "Errore scrittura memoria condivisa stato simulazione!");
        exit(EXIT_FAILURE);
    }

    // Controllo che tutti gli operatori siano stati terminati
    if(!attendi_azione_processi("operatori", "terminati", id_sem_ctrl_operatori, IDX_SEGNALA_OPERATORI, NOF_WORKERS)) {
        exit(EXIT_FAILURE);
    }

    // Controllo che tutti gli utenti siano stati terminati
    if(!attendi_azione_processi("utenti", "terminati", id_sem_ctrl_utenti, IDX_SEGNALA_UTENTI, NOF_USERS)) {
        exit(EXIT_FAILURE);
    }

    // Controllo che tutti i terminali siano stati terminati
    if(!attendi_azione_processi("terminali", "terminati", id_sem_ctrl_terminali, IDX_SEGNALA_TERMINALI, NUM_TERMINALI)) {
        exit(EXIT_FAILURE);
    }

    sleep_ns(50e6);

    return EXIT_SUCCESS;
}
