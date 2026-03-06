#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

#include <unistd.h>
#include <signal.h>
#include <sys/types.h>



// --- MACRO GENERALI ---
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256
// Lunghezza buffer supporto output log
#define LOG_BUF_SIZE 4096
// Valore timeout (secondi) per sem_wait_zero()
#define TIMEOUT_VALUE_SEM 5

// Macro per numero di argomenti per ogni processo
#define ARG_COUNT_RESPONSABILE_MENSA 4
#define ARG_COUNT_OPERATORE          2
#define ARG_COUNT_UTENTE             4
#define ARG_COUNT_TERMINALE          3
#define ARG_COUNT_COMM_DISORDER      3
#define ARG_COUNT_ADD_NEW_USERS      3



// --- UTILITY STRINGHE ---
// Macro per gestione semplificata stringhe
#define strequals(str1, str2) (strcmp(str1, str2) == 0)
#define strconcat(dst, src, max_len) strncat(dst, src, max_len - strlen(dst) - 1)



// --- LOG SU CONSOLE ---
// Macro per i colori dei log
#ifdef LOG_COLOR
#define LOG_COLOR_END    "\033[0m"
#define LOG_COLOR_GREEN  "\033[0;32m"
#define LOG_COLOR_YELLOW "\033[0;33m"
#define LOG_COLOR_RED    "\033[0;31m"
#define LOG_COLOR_CYAN   "\033[0;36m"
#define LOG_COLOR_PURPLE "\033[1;35m"
#define LOG_COLOR_BLUE   "\033[1;34m"
#define LOG_COLOR_WHITE  "\033[0;37m"
#else
#define LOG_COLOR_END    ""
#define LOG_COLOR_GREEN  ""
#define LOG_COLOR_YELLOW ""
#define LOG_COLOR_RED    ""
#define LOG_COLOR_CYAN   ""
#define LOG_COLOR_PURPLE ""
#define LOG_COLOR_BLUE   ""
#define LOG_COLOR_WHITE  ""
#endif // LOG_COLOR

// Utilita' per il logging su console
#define LOG_ERROR(process, fmt, ...) fprintf(stderr, LOG_COLOR_RED "[%6d] " process ": " fmt LOG_COLOR_END "\n", getpid(), ##__VA_ARGS__)
void LOG_RSP(int id_sem, const char *fmt, ...);
void LOG_OPR(int id_sem, const char *fmt, ...);
void LOG_USR(int id_sem, const char *fmt, ...);
void LOG_TER(int id_sem, const char *fmt, ...);
void LOG_COMM_DIS(int id_sem, const char *fmt, ...);
void LOG_NEW_USRS(int id_sem, const char *fmt, ...);



// --- CHIAVI RISORSE IPC PER ftok() ---
// Segmenti di memoria condivisa
#define KEY_SHMEM_STATISTICHE              0x01
#define KEY_SHMEM_STAZIONI                 0x02
#define KEY_SHMEM_PARAMETRI_AUSILIARI      0x03
#define KEY_SHMEM_STATO_SIMULAZIONE        0x04

// Semafori
#define KEY_SEM_STDOUT                     0x11
#define KEY_SEM_STATO_SIMULAZIONE          0x12
#define KEY_SEM_CTRL_OPERATORI             0x13
#define KEY_SEM_CTRL_UTENTI                0x14
#define KEY_SEM_CTRL_TERMINALI             0x15
#define KEY_SEM_TICKET_UTENTI              0x16
#define KEY_SEM_TAVOLI                     0x17
#define KEY_SEM_COUNT_OPERATORI_ATTESA     0x18
#define KEY_SEM_SEATS_OPERATORI_PRIMI      0x19
#define KEY_SEM_SEATS_OPERATORI_SECONDI    0x1A
#define KEY_SEM_SEATS_OPERATORI_CAFFE      0x1B
#define KEY_SEM_SEATS_OPERATORI_CASSA      0x1C
#define KEY_SEM_SRVC_UTENTI_PRIMI          0x1D
#define KEY_SEM_SRVC_UTENTI_SECONDI        0x1E
#define KEY_SEM_SRVC_UTENTI_CAFFE          0x1F
#define KEY_SEM_SRVC_UTENTI_CASSA          0x20
#define KEY_SEM_ATTESA_GRUPPI              0x21
#define KEY_SEM_COUNT_GRUPPI               0x22
#define KEY_SEM_MUTEX_GRUPPI               0x23

// Code di messaggi
#define KEY_MQUEUE_COMUNICAZIONI_RESP      0x31
#define KEY_MQUEUE_TICKET_UTENTI           0x32
#define KEY_MQUEUE_TAVOLI                  0x33
#define KEY_MQUEUE_SEATS_OPERATORI_PRIMI   0x34
#define KEY_MQUEUE_SEATS_OPERATORI_SECONDI 0x35
#define KEY_MQUEUE_SEATS_OPERATORI_CAFFE   0x36
#define KEY_MQUEUE_SEATS_OPERATORI_CASSA   0x37
#define KEY_MQUEUE_SRVC_UTENTI_PRIMI       0x38
#define KEY_MQUEUE_SRVC_UTENTI_SECONDI     0x39
#define KEY_MQUEUE_SRVC_UTENTI_CAFFE       0x3A
#define KEY_MQUEUE_SRVC_UTENTI_CASSA       0x3B
#define KEY_MQUEUE_ASSEGNAZIONE_OPERATORI  0x3C



// --- GESTIONE TERMINALI ---
#define NUM_TERMINALI 2
#define TERM_LABEL_TICKET "TIMBRATRICE"
#define TERM_LABEL_TABLES "TAVOLI"



// --- CODICI PER STATO DELLA SIMULAZIONE ---
// Stati della simulazione
#define SIM_STATUS_INIT_RESPONSABILE 0xFF
#define SIM_STATUS_START_DAY         0x00
#define SIM_STATUS_OPEN              0x01
#define SIM_STATUS_CLOSE             0x02
#define SIM_STATUS_END_DAY           0x03
#define SIM_STATUS_END_SIM           0x04

// Macro per stabilire se si puo' inviare il COMMUNICATION DISORDER
#define CHECK_SIM_STATUS_FOR_COMM_DISRD(ss) ((ss) == SIM_STATUS_START_DAY || (ss) == SIM_STATUS_OPEN)

// Macro per stabilire se si possono creare nuovi UTENTI
#define CHECK_SIM_STATUS_FOR_NEW_USRS(ss) ((ss) != SIM_STATUS_INIT_RESPONSABILE && (ss) != SIM_STATUS_END_SIM)

// Numero tipo di processi a cui segnalare lo stato
#define NUM_TIPO_PROCESSI 3
// Index per impostare/leggere il semaforo che segnala gli stati 
#define IDX_SEGNALA_OPERATORI 0
#define IDX_SEGNALA_UTENTI    1
#define IDX_SEGNALA_TERMINALI 2



// --- GESTIONE PROTOCOLLI DELLE CODE ---
/**
 * -- Protocollo MCP (Mess Control Protocol) --
 * 
 * Usato da un processo figlio o esterno per
 * comunicare con il responsabile in modo da
 * alterare lo stato della simulazione.
 */
// - Formato richiesta -
typedef struct MCPRequest {
    long type;
    pid_t client;
    int64_t payload;
} MCPRequest;

// - Formato risposta -
typedef struct MCPResponse {
    long type;
    pid_t server;
    int64_t status_code;
} MCPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define MCP_TYP_PROC_INT   0xFD
#define MCP_TYP_NEW_USRS   0xFE // Lavoro più lento da eseguire
#define MCP_TYP_COMM_DISRD 0xFF

// - Codici di stato della risposta -
#define MCP_CODE_SUCCESS   0x00
#define MCP_CODE_REJECTED  0x01
#define MCP_CODE_ERROR     0x02

/**
 * -- Protocollo SIP (Service Interaction Protocol) --
 * 
 * Protocollo usato dagli utenti per richiedere servizi
 * agli addetti. Usato per i ticket, alle stazioni di
 * distribuzione cibo, cassa e tavoli.
 * Viene anche usato dal responsabile alla chiusura
 * della mensa per congedare gli utenti in attesa nelle
 * code.
 */
// - Formato richiesta -
typedef struct SIPRequest {
    long type;
    pid_t client;
    uint64_t time_enqueue;
    int64_t payload;
} SIPRequest;

// - Formato risposta -
typedef struct SIPResponse {
    long type;
    pid_t server;
    int64_t status_code;
    uint64_t time_served;
    int i_sem;    // Usato solo in PRIMI, SECONDI, CAFFÈ, CASSA
    double price; // Usato solo in CASSA
} SIPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define SIP_TYP_INT_SRVC   0xF9
#define SIP_TYP_COMM_DISRD 0xFA // Inviato solo in CASSA
#define SIP_TYP_PROC_RETR  0xFB // Inviato solo in PRIMI, SECONDI
#define SIP_TYP_PROC_WAIT  0xFC

// - Codici di stato della risposta -
#define SIP_CODE_AVAILABLE 0x00
#define SIP_CODE_FINISHED  0x01 // Inviato solo da PRIMI, SECONDI
#define SIP_CODE_STOP_WAIT 0x02

// - Gestione bitwise del payload per le categorie scelte
#define SIP_BW_FIRST_CAT   01
#define SIP_BW_SECOND_CAT  02
#define SIP_BW_COFFEE_CAT  04
#define SIP_BW_DISCOUNT   010

#define SIP_BW_SET_FIELD(payload, field) ((payload) | (field))
#define SIP_BW_IS_FIELD_SET(payload, field) ((payload) & (field))

/**
 * -- Protocollo WNP (Workstation Notification Protocol) --
 * 
 * Usato dagli operatori per notificare/attendere un posto
 * di lavoro alla stazione a cui sono stati assegnati.
 */
// - Formato notifica -
typedef struct WNPMessage {
    long type;
    pid_t peer;
    int64_t payload;
} WNPMessage;

// - Tipi di notifica (da priorità più alta a più bassa) -
#define WNP_TYP_INT_WAIT  0xF7
#define WNP_TYP_AVAIL     0xF8

/**
 * -- Protocollo OSP (Operator Scheduling Protocol) --
 * 
 * Utilizzato dal responsabile per notificare agli
 * operatori a quali stazioni sono state assegnate.
 */
// - Formato richiesta -
typedef struct OSPRequest {
    long type;
    pid_t client;
    int64_t payload;
} OSPRequest;

// - Formato risposta -
typedef struct OSPResponse {
    long type;
    pid_t server;
    int64_t status_code;
} OSPResponse;

// - Tipi di richiesta -
#define OSP_TYP_ASSIGN_OPR 0xF6

// - Codici stato della risposta -
#define OSP_CODE_SUCCESS   0x00
#define OSP_CODE_ERROR     0x01



// --- MACRO PROBABILITÀ E PERCENTUALI ---
// Valori percentuali probabilità
#define PROB_PRENDI_CAFFE 70
#define PROB_VA_IN_PAUSA 50

// Macro per generare un probabilità
#define GENERA_PROBABILITA(percent) (rand() % 100 < (percent))

// Macro percentuali politiche di refill
#define PERCENT_AVG_REFILL_TIME  35

// Tempo consumazione pasto MIN +/- PERCENTUALE
#define NUM_MIN_CONSUMAZIONE_PRIMO   10
#define NUM_MIN_CONSUMAZIONE_SECONDO 15
#define NUM_MIN_CONSUMAZIONE_CAFFE    5
#define PERCENT_CONSUMAZIONE_PASTO   30

// tempo della pausa MIN +/- PERCENTUALE
#define NUM_MIN_PERIODO_PAUSA 15
#define PERCENT_PERIODO_PAUSA 30



// --- GESTIONE PARAMETRI AUSILIARI ---
typedef struct AuxParams {
    uint64_t n_nano_secs;
    int avg_srvc_ticket;
    double discount_percent;
    int nof_pause;
} AuxParams;



// --- UTILITÀ GENERALI ---
// Funzioni per convertire stringhe in numeri interi
int string_to_int(const char *s, int *i);

// Funzione per convertire stringhe in numeri reali
int string_to_real(const char *s, double *d);

// Funzione per generare un numero casuale nell'intervallo (%) del valore specificato
int genera_valore_intervallo_percent(int avg, int percent);

// Funzione per semplificare lo sleep in nanosecondi
void sleep_ns(uint64_t ns);

// Funzione equivalente a time(NULL) ma con precisione al nanosecondo
// Restituisce il numero di nanosecondi a partire da 00:00:00 1 gennaio 1970
uint64_t time_ns(void);

// Funzione per semplificare gestione dei segnali
void handle_signal(int sig, void (*handler)(int));

// Funzione per rimuovere caratteri \n e \r da stringhe lette da file
void remove_crlf_from_line(char *line);

#endif // __UTILITY_H__
