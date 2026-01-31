#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
//da togliere dopo aver implementato il conteggio degli utenti in attesa in message_queue.c
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/msg.h>

// --- MACRO GLOBALI ---
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256

// Lunghezza buffer support output log
#define LOG_BUF_SIZE 4096

// Valore timeout (secondi) per sem_wait_zero()
#define TIMEOUT_VALUE_SEM 5

// Macro per numero di argomenti per ogni processo
#define ARG_COUNT_RESPONSABILE_MENSA 4
#define ARG_COUNT_OPERATORE 3
#define ARG_COUNT_UTENTE 2

// Macro per i colori dei log
#ifdef LOG_COLOR
#define LOG_COLOR_END    "\033[0m"
#define LOG_COLOR_GREEN  "\033[0;32m"
#define LOG_COLOR_YELLOW "\033[0;33m"
#define LOG_COLOR_RED    "\033[0;31m"
#define LOG_COLOR_CYAN   "\033[0;36m"
#else
#define LOG_COLOR_END    ""
#define LOG_COLOR_GREEN  ""
#define LOG_COLOR_YELLOW ""
#define LOG_COLOR_RED    ""
#define LOG_COLOR_CYAN   ""
#endif // LOG_COLOR

// Macro per il logging su console
#define LOG(process, fmt, ...)        printf(                      "[%5d] " process ": " fmt "\n",               getpid(), ##__VA_ARGS__); fflush(stdout)
#define LOG_ERROR(process, fmt, ...) fprintf(stderr, LOG_COLOR_RED "[%5d] " process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__); fflush(stdout)

#define LOG_RSP(fmt, ...) printf(LOG_COLOR_YELLOW "[%5d] RESPONSABILE MENSA: " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__); fflush(stdout)
#define LOG_OPR(fmt, ...) printf(LOG_COLOR_GREEN  "[%5d] OPERATORE: "          fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__); fflush(stdout)
#define LOG_USR(fmt, ...) printf(LOG_COLOR_CYAN   "[%5d] UTENTE: "             fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__); fflush(stdout)

// Macro per gestione semplificata stringhe
#define strequals(str1, str2) (strcmp(str1, str2) == 0)
//#define strconcat(dst, src, dst_size) snprintf(dst + strlen(dst), (dst_size) - strlen(dst), "%s", src)

// -- TIPI DI MESSAGGI PER LE CODE --
#define MQUEUE_TYPE_STD_USER_ARRIVED         0x01
#define MQUEUE_TYPE_POSTO_LAVORO_DISPONIBILE 0x02
#define MQUEUE_TYPE_POSTO_TAVOLO_DISPONIBILE 0x03

// -- IDENTIFICATORI RISORSE IPC PER ftok() --
#define ID_SHMEM_STAT                  0x01
#define ID_SHMEM_STAZIONI              0x02
#define ID_SHMEM_SSTATUS               0x03
#define ID_SHMEM_AUX_PAR               0x04

#define ID_MQUEUE_UTENTI_PRIMI         0x11
#define ID_MQUEUE_UTENTI_SECONDI       0x12
#define ID_MQUEUE_UTENTI_DESSERT       0x13
#define ID_MQUEUE_UTENTI_CASSA         0x14
#define ID_MQUEUE_OPERATORI_PRIMI      0x15
#define ID_MQUEUE_OPERATORI_SECONDI    0x16
#define ID_MQUEUE_OPERATORI_DESSERT    0x17
#define ID_MQUEUE_OPERATORI_CASSA      0x18
#define ID_MQUEUE_TABLE_SEATS          0x19

#define ID_SEM_CTRL_OPERATORI          0x21
#define ID_SEM_CTRL_UTENTI             0x22
#define ID_SEM_SEATS_OPERATORI_PRIMI   0x23
#define ID_SEM_SEATS_OPERATORI_SECONDI 0x24
#define ID_SEM_SEATS_OPERATORI_DESSERT 0x25
#define ID_SEM_SEATS_OPERATORI_CASSA   0x26
#define ID_SEM_SRVC_UTENTI_PRIMI       0x27
#define ID_SEM_SRVC_UTENTI_SECONDI     0x28
#define ID_SEM_SRVC_UTENTI_DESSERT     0x29
#define ID_SEM_SRVC_UTENTI_CASSA       0x2A
#define ID_SEM_TABLE_SEATS             0x2B

// -- STATI DELLA SIMULAZIONE --
#define SSTATUS_START_DAY 0x00
#define SSTATUS_OPEN      0x01
#define SSTATUS_END_DAY   0x02
#define SSTATUS_END_SIM   0x03

// -- SEGNALI PERSONALIZZATI --
#define SIG_EVENTO_MENSA SIGUSR1
#define SIG_FIGLIO_INT   SIGUSR2

// -- MACRO PER UTENTI E OPERATORI --
#define PROB_PRENDI_DESSERT 70
#define PROB_PRENDI_CAFFE 50
#define PROB_VA_IN_PAUSA 30

#define GENERA_PROBABILITA(percent) (rand() % 100 < (percent))

#define NUM_MIN_CONSUMAZIONE_PASTO 10
#define PERCENT_CONSUMAZIONE_PASTO 30

#define NUM_MIN_PERIODO_PAUSA 15
#define PERCENT_PERIODO_PAUSA 30

// --- GESTIONE PARAMETRI AUSILIARI ---
typedef struct AuxParams {
    int n_nano_secs;
    int overload_threshold;
    int nof_table_seats;
    int nof_pause;
} AuxParams;

// --- COMUNICAZIONE UTENTE OPERATORE ---
#define NUM_CATEGORIE_PIATTI 4

#define CODICE_CATEGORIA_FINITA -1
#define CODICE_PIATTO_NON_SCELTO -2

typedef enum FiltroPiatto {
    FP_NESSUNO = -1, // Usato per indicare piatto non scelto
    FP_PRIMO = 0,    // Usato per indicare il primo
    FP_SECONDO = 1,  // Usato per indicare il secondo
    FP_DOLCE = 2,    // Usato per indicare il dolce
    FP_CAFFE = 3,    // Usato per indicare il caffe'
    FP_TUTTI = 4     // Usato per la cassa (considera tutti i piatti)
} FiltroPiatto;

#define CATEGORIA_TO_STR(c) ( \
    (c) == FP_PRIMO ? "PRIMI" : ( \
        (c) == FP_SECONDO ? "SECONDI" : ( \
            (c) == FP_DOLCE ? "DOLCI" : ( \
                (c) == FP_CAFFE ? "CAFFE'" : "NESSUNA" \
            ) \
        ) \
    ) \
)

typedef struct UserRequest {
    pid_t user_pid;
    FiltroPiatto filter;
    int menu[NUM_CATEGORIE_PIATTI];
    struct timespec tempo_arrivo;
} UserRequest;

typedef struct OperatorResponse {
    union {
        int available;
        double price;
    };
    int sem_idx;
} OperatorResponse;

// --- UTILITA' CLOCK ---
typedef struct SimClock {
    time_t clock;
    int day;
    int ns_in_min;
} SimClock;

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
void sleep_ns(time_t ns);

// Funzione per semplificare gestione dei segnali
void handle_signal(int sig, void (*handler)(int));

#endif //__UTILITY_H__
