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
#define ARG_COUNT_OPERATORE 2
#define ARG_COUNT_UTENTE 4
#define ARG_COUNT_COMM_DISORDER 3
#define ARG_COUNT_ADD_NEW_USERS 3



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
#else
#define LOG_COLOR_END    ""
#define LOG_COLOR_GREEN  ""
#define LOG_COLOR_YELLOW ""
#define LOG_COLOR_RED    ""
#define LOG_COLOR_CYAN   ""
#define LOG_COLOR_PURPLE ""
#define LOG_COLOR_BLUE   ""
#endif // LOG_COLOR

// Utilita' per il logging su console
#define LOG_ERROR(process, fmt, ...) fprintf(stderr, LOG_COLOR_RED "[%6d] " process ": " fmt LOG_COLOR_END "\n", getpid(), ##__VA_ARGS__)
void LOG_RSP(int id_sem, const char *fmt, ...);
void LOG_OPR(int id_sem, const char *fmt, ...);
void LOG_USR(int id_sem, const char *fmt, ...);
void LOG_COMM_DIS(int id_sem, const char *fmt, ...);
void LOG_NEW_USRS(int id_sem, const char *ftm, ...);



// --- CHIAVI RISORSE IPC PER ftok() ---
// Segmenti di memoria condivisa
#define KEY_SHMEM_STATISTICHE              0x01
#define KEY_SHMEM_STAZIONI                 0x02
#define KEY_SHMEM_PARAMETRI_AUSILIARI      0x03
#define KEY_SHMEM_SIM_STATUS               0x04

// Semafori
#define KEY_SEM_STDOUT                     0x11
#define KEY_SEM_SIM_STATUS                 0x12
#define KEY_SEM_CTRL_OPERATORI             0x13
#define KEY_SEM_CTRL_UTENTI                0x14
#define KEY_SEM_TICKET_UTENTI              0x15
#define KEY_SEM_TABLE_SEATS                0x16
#define KEY_SEM_SEATS_OPERATORI_PRIMI      0x17
#define KEY_SEM_SEATS_OPERATORI_SECONDI    0x18
#define KEY_SEM_SEATS_OPERATORI_CAFFE      0x19
#define KEY_SEM_SEATS_OPERATORI_CASSA      0x1A
#define KEY_SEM_SRVC_UTENTI_PRIMI          0x1B
#define KEY_SEM_SRVC_UTENTI_SECONDI        0x1C
#define KEY_SEM_SRVC_UTENTI_CAFFE          0x1D
#define KEY_SEM_SRVC_UTENTI_CASSA          0x1E

// Code di messaggi
#define KEY_MQUEUE_COMUNICAZIONI_RESP      0x21
#define KEY_MQUEUE_TICKET_UTENTI           0x22
#define KEY_MQUEUE_TABLE_SEATS             0x23
#define KEY_MQUEUE_SEATS_OPERATORI_PRIMI   0x24
#define KEY_MQUEUE_SEATS_OPERATORI_SECONDI 0x25
#define KEY_MQUEUE_SEATS_OPERATORI_CAFFE   0x26
#define KEY_MQUEUE_SEATS_OPERATORI_CASSA   0x27
#define KEY_MQUEUE_SRVC_UTENTI_PRIMI       0x28
#define KEY_MQUEUE_SRVC_UTENTI_SECONDI     0x29
#define KEY_MQUEUE_SRVC_UTENTI_CAFFE       0x2A
#define KEY_MQUEUE_SRVC_UTENTI_CASSA       0x2B
#define KEY_MQUEUE_ASSEGNAZIONE_OPERATORI  0x2C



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
#define CHECK_SIM_STATUS_FOR_NEW_USRS(ss) ((ss) == SIM_STATUS_START_DAY || (ss) == SIM_STATUS_OPEN)

// Numero tipo di processi a cui segnalare lo stato
#define NUM_TIPO_PROCESSI 2
// Index per impostare/leggere il semaforo che segnala gli stati 
#define IDX_SEGNALA_OPERATORI 0
#define IDX_SEGNALA_UTENTI 1



// --- GESTIONE PROTOCOLLI DELLE CODE ---
/**
 * -- Protocollo MCP (Mess Control Protocol) --
 * 
 * Usato da un processo figlio o esterno per
 * comunicare con il RESPONSABILE in modo da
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
#define MCP_CODE_OVERTIME  0x01
#define MCP_CODE_ERROR     0x02

/**
 * -- Protocollo SIP (Service Interaction Protocol) --
 * 
 * Usato dagli UTENTI per comunicare agli OPERATORI
 * delle stazioni, che vogliono essere serviti.
 * Usato anche dal RESPONSABILE, alla chiusura della
 * mensa per comunicare agli OPERATORI di non accettare
 * più UTENTI, e per Congedare gli UTENTI in coda.
 */
// - Formato richiesta -
typedef MCPRequest SIPRequest;

// - Formato risposta -
typedef struct SIPResponse {
    long type;
    pid_t server;
    int64_t status_code;
    int i_sem;
    double price;
} SIPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define SIP_TYP_INT_SRVC   0xF9
#define SIP_TYP_COMM_DISRD 0xFA
#define SIP_TYP_PROC_RETR  0xFB
#define SIP_TYP_PROC_WAIT  0xFC

// - Codici di stato della risposta -
#define SIP_CODE_AVAILABLE 0x00
#define SIP_CODE_FINISHED  0x01
#define SIP_CODE_STOP_WAIT 0x02

// - Gestione bitwise del payload per le categorie scelte
#define SIP_BW_FIRST_CAT 01
#define SIP_BW_SECOND_CAT 02
#define SIP_BW_COFFEE_CAT 04

#define SIP_BW_CHOOSE_CAT(payload, category) ((payload) | (category))
#define SIP_BW_IS_CHOSEN_CAT(payload, category) ((payload) & (category))

/**
 * -- Protocollo TNP (Table Notification Protocol) --
 * 
 * Usato dagli UTENTI per cercare o notificare la 
 * disponibilità di un posto a tavola.
 */
// - Formato richiesta -
typedef MCPRequest TNPRequest;

// - Formato risposta -
typedef struct TNPResponse {
    long type;
    pid_t server;
    int64_t status_code;
    int i_sem;
} TNPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define TNP_TYP_INT_RECV   0xF7
#define TNP_TYP_PROC_WAIT  0xF8

// - Codici di stato della risposta -
#define TNP_CODE_AVAILABLE 0x00
#define TNP_CODE_STOP_WAIT 0x01

/**
 * -- Protocollo WNP (Workstation Notification Protocol) --
 * 
 * Usato dagli OPERATORI per cercare o notificare la 
 * disponibilità di un posto di lavoro alla stazione.
 */
// - Formato richiesta -
typedef MCPRequest WNPRequest;

// - Formato risposta -
typedef TNPResponse WNPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define WNP_TYP_INT_RECV   0xF5
#define WNP_TYP_PROC_WAIT  0xF6

// - Codici di stato della risposta -
#define WNP_CODE_AVAILABLE 0x00
#define WNP_CODE_STOP_WAIT 0x01

/**
 * -- Protocollo OSP (Operator Scheduling Protocol) --
 * 
 * Usato dagli OPERATORI per determinare a che stazione
 * sono stati assegnati dal RESPONSABILE.
 * Non è un protocollo che prevede una richiesta/risposta,
 * il RESPONSABILE invia un ordine.
 */
// - Formato richiesta -
typedef MCPRequest OSPRequest;

// - Formato risposta -
typedef MCPResponse OSPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define OSP_TYP_ASSIGN_OPR 0xF4

// - Codici di stato della risposta -
#define OSP_CODE_SUCCESS   0x00

/**
 * -- Protocollo UTMP (User Ticket Management Protocol) --
 * 
 * Usato per gestire la validatrice dei ticket degli UTENTI.
 * Il RESPONSABILE invia un messaggi per sbloccare il primo
 * UTENTE. Quando ogni UTENTE termina invia un messaggio
 * Per sbloccare il successivo.
 */

// - Formato richiesta -
typedef MCPRequest UTMPRequest;

// - Formato risposta -
typedef MCPResponse UTMPResponse;

// - Tipi di richiesta (da priorità più alta a più bassa) -
#define UTMP_TYP_INT_RECV   0xF2
#define UTMP_TYP_PROC_WAIT  0xF3

// - Codici di stato della risposta -
#define UTMP_CODE_ENDRS_TCK 0x00
#define UTMP_CODE_STOP_WAIT 0x01



// --- MACRO PROBABILITÀ E PERCENTUALI ---
// Valori percentuali probabilità
#define PROB_PRENDI_CAFFE 70
#define PROB_VA_IN_PAUSA 30

// Macro per generare un probabilità
#define GENERA_PROBABILITA(percent) (rand() % 100 < (percent))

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
    int nof_table_seats;
    int nof_pause;
} AuxParams;



// --- UTILITÀ CLOCK ---
typedef struct SimClock {
    uint64_t clock;
    int day;
    uint64_t n_nano_secs;
} SimClock;

void set_clock_time(SimClock *clock, int hh, int mm);
int compare_clock_time(const SimClock *clock, int hh, int mm);
int in_range_clock_time(const SimClock *clock, int mm, int shh, int smm, int ehh, int emm);
void step_clock_time(SimClock *clock);
int get_clock_minutes(const SimClock *clock);
int get_clock_hours(const SimClock *clock);



// --- UTILITÀ STATISTICHE ---
// Struct delle statistiche
typedef struct {

    // --- UTENTI ---
    int num_utenti_serviti_tot;     // Hanno ricevuto primo, secondo (1 o entrambi) e hanno mangiato
    int num_utenti_non_serviti_tot; // Non hanno ricevuto ne primo ne secondo
    int num_utenti_rinuncia_tot;    // Sono stati serviti ma non hanno mangiato
    
    int num_utenti_serviti_day;
    int num_utenti_non_serviti_day;
    int num_utenti_rinuncia_day;

    int num_utenti_serviti_avg_day;
    int num_utenti_non_serviti_avg_day;
    int num_utenti_rinuncia_avg_day;

    // --- OPERATORI E PAUSE ---
    int num_operatori_attivi_tot;   // Numero di operatori che hanno lavorato almeno una volta
    int num_pause_tot;

    int num_operatori_attivi_day;
    int num_pause_day;

    // --- PIATTI DISTRIBUITI ---
    int num_piatti_tot;
    int num_primi_piatti_tot;
    int num_secondi_piatti_tot;
    int num_dolci_tot;

    int num_piatti_day;
    int num_primi_piatti_day;
    int num_secondi_piatti_day;
    int num_dolci_day;

    // Medie
    int num_piatti_avg_day;
    int num_primi_piatti_avg_day;
    int num_secondi_piatti_avg_day;
    int num_dolci_avg_day;

    // --- PIATTI AVANZATI ---
    int num_piatti_avanzati_tot;
    int num_primi_piatti_avanzati_tot;
    int num_secondi_piatti_avanzati_tot;
    int num_dolci_avanzati_tot;

    int num_piatti_avanzati_day;
    int num_primi_piatti_avanzati_day;
    int num_secondi_piatti_avanzati_day;
    int num_dolci_avanzati_day;

    // Medie
    int num_piatti_avanzati_avg_day;
    int num_primi_piatti_avanzati_avg_day;
    int num_secondi_piatti_avanzati_avg_day;
    int num_dolci_avanzati_avg_day;

    // --- TEMPI DI ATTESA ---
    
    // Accumulatori Totali
    double tempo_attesa_totale;
    double tempo_attesa_primi_totale;
    double tempo_attesa_secondi_totale;
    double tempo_attesa_dolci_totale;
    double tempo_attesa_cassa_totale;

    // Accumulatori Giornalieri
    double tempo_attesa_day;
    double tempo_attesa_primi_day;
    double tempo_attesa_secondi_day;
    double tempo_attesa_dolci_day;
    double tempo_attesa_cassa_day;

    // Contatori Servizi
    // Totali
    int num_servizi_primi_tot;
    int num_servizi_secondi_tot;
    int num_servizi_dolci_tot;
    int num_servizi_cassa_tot;
    // Giornalieri
    int num_servizi_primi_day;
    int num_servizi_secondi_day;
    int num_servizi_dolci_day;
    int num_servizi_cassa_day;

    // Medie Calcolate
    // Totali
    double tempo_attesa_medio_tot;
    double tempo_attesa_medio_primi_tot;
    double tempo_attesa_medio_secondi_tot;
    double tempo_attesa_medio_dolci_tot;
    // Giornalieri
    double tempo_attesa_medio_avg_day;
    double tempo_attesa_medio_primi_avg_day;
    double tempo_attesa_medio_secondi_avg_day;
    double tempo_attesa_medio_dolci_avg_day;

    // --- INCASSO ---
    double incasso_day;
    double incasso_tot;
    double incasso_day_avg;

} Statistiche;

// Funzioni che operano sulle statistiche
void inizializzazione_statistiche(Statistiche *stats);
void aggiornamento_statistiche(Statistiche *stat);
void azzeramento_statistiche_giornaliere(Statistiche *stat);
void stampa_statistiche_giornaliere(const Statistiche *stat, int giorno);
void stampa_statistiche(Statistiche *stat, FILE *file_stat);
void stampa_statistiche_finali(const Statistiche *stat, int giorni_totali);

// Creazione file .txt delle statistiche
void inizializza_file_output(const char *filename);
void salva_statistiche_giornaliere_txt(const char *filename, const Statistiche *stat, int giorno);
void salva_statistiche_finali_txt(const char *filename, const Statistiche *stat, int giorni_totali);

// Creazione file .csv delle statistiche
void inizializza_file_output_csv(const char *filename);
void salva_statistiche_giornaliere_csv(const char *filename, const Statistiche *stat, int giorno);
void salva_statistiche_finali_csv(const char *filename, const Statistiche *stat, int giorni_totali);



// --- UTILITÀ GENERALI ---
// Funzioni per convertire stringhe in numeri interi/reali
int string_to_int(const char *s, int *i);
int string_to_real(const char *s, double *d);

// Funzione per generare un numero casuale nell'intervallo (%) del valore specificato
int genera_valore_intervallo(int val, int percent);

// Funzione per semplificare lo sleep in nanosecondi
void sleep_ns(uint64_t ns);

// Funzione per semplificare gestione dei segnali
void handle_signal(int sig, void (*handler)(int));

// Funzione per rimuovere caratteri \n e \r da stringhe lette da file
void remove_crlf_from_line(char *line);

// Effettua una fork() su operatore mensa e esegue, il processo specificato, con execve
// Tutti i processi dello stesso tipo vengono messi nello stesso process group
int crea_sub_processo(const char *process, char *const *argv, pid_t *pgid);

#endif // __UTILITY_H__
