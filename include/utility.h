#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

// --- MACRO GLOBALI ---
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256

// Lunghezza buffer supporto output log
#define LOG_BUF_SIZE 4096

// Valore timeout (secondi) per sem_wait_zero()
#define TIMEOUT_VALUE_SEM 5

// Macro per numero di argomenti per ogni processo
#define ARG_COUNT_RESPONSABILE_MENSA 4
#define ARG_COUNT_OPERATORE 3
#define ARG_COUNT_UTENTE 2
#define ARG_COUNT_COMM_DISORDER 3

// -- LOG SU CONSOLE --
// Macro per i colori dei log
#ifdef LOG_COLOR
#define LOG_COLOR_END    "\033[0m"
#define LOG_COLOR_GREEN  "\033[0;32m"
#define LOG_COLOR_YELLOW "\033[0;33m"
#define LOG_COLOR_RED    "\033[0;31m"
#define LOG_COLOR_CYAN   "\033[0;36m"
#define LOG_COLOR_PURPLE "\033[0;35m"
#else
#define LOG_COLOR_END    ""
#define LOG_COLOR_GREEN  ""
#define LOG_COLOR_YELLOW ""
#define LOG_COLOR_RED    ""
#define LOG_COLOR_CYAN   ""
#define LOG_COLOR_PURPLE ""
#endif // LOG_COLOR

// Macro per il logging su console (stampa su stderr perche' non e' bufferizzato)
#define LOG(process, fmt, ...)       fprintf(stderr,                  "[%6d] " process ": "            fmt "\n",               getpid(), ##__VA_ARGS__)
#define LOG_ERROR(process, fmt, ...) fprintf(stderr, LOG_COLOR_RED    "[%6d] " process ": "            fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_RSP(fmt, ...)            fprintf(stderr, LOG_COLOR_YELLOW "[%6d] RESPONSABILE MENSA: "     fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_OPR(fmt, ...)            fprintf(stderr, LOG_COLOR_GREEN  "[%6d] OPERATORE: "              fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_USR(fmt, ...)            fprintf(stderr, LOG_COLOR_CYAN   "[%6d] UTENTE: "                 fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_COMM_DIS(fmt, ...)       fprintf(stderr, LOG_COLOR_PURPLE "[%6d] COMMUNICATION DISORDER: " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)

// -- UTILITY MACRO --
// Macro per gestione semplificata stringhe
#define strequals(str1, str2) (strcmp(str1, str2) == 0)
#define strconcat(dst, src, max_len) strncat(dst, src, max_len - strlen(dst) - 1)

// -- TIPI DI MESSAGGI PER LE CODE --
// Protocollo code stazioni/tavoli
#define MQUEUE_PROT_TERMINA_RICEZIONE  0x01                                // Priorita' piu' alta
#define MQUEUE_PROT_COMM_DISORDER      (MQUEUE_PROT_TERMINA_RICEZIONE + 1)
#define MQUEUE_PROT_PROCESSO_IN_ATTESA (MQUEUE_PROT_COMM_DISORDER     + 2) // Priorita' piu' bassa

// -- STATI DELLA SIMULAZIONE --
#define SIM_STATUS_INIT_RESPONSABILE    0xFF
#define SIM_STATUS_MIDNIGHT             0x00
#define SIM_STATUS_START_DAY            0x01
#define SIM_STATUS_OPEN                 0x02
#define SIM_STATUS_CLOSE                0x03
#define SIM_STATUS_END_DAY              0x04
#define SIM_STATUS_END_SIM              0x05

// -- CHIAVI RISORSE IPC PER ftok() --
// Segmenti di memoria condivisa
#define KEY_SHMEM_STATISTICHE           0x01
#define KEY_SHMEM_STAZIONI              0x02
#define KEY_SHMEM_PARAMETRI_AUSILIARI   0x03
#define KEY_SHMEM_SIM_STATUS            0x04
#define KEY_SHMEM_NEW_USERS             0x05

// Semafori
#define KEY_SEM_SIM_STATUS              0x11
#define KEY_SEM_CTRL_OPERATORI          0x12
#define KEY_SEM_CTRL_UTENTI             0x13
#define KEY_SEM_TABLE_SEATS             0x14
#define KEY_SEM_SEATS_OPERATORI_PRIMI   0x15
#define KEY_SEM_SEATS_OPERATORI_SECONDI 0x16
#define KEY_SEM_SEATS_OPERATORI_CAFFE   0x17
#define KEY_SEM_SEATS_OPERATORI_CASSA   0x18
#define KEY_SEM_SRVC_UTENTI_PRIMI       0x19
#define KEY_SEM_SRVC_UTENTI_SECONDI     0x1A
#define KEY_SEM_SRVC_UTENTI_CAFFE       0x1B
#define KEY_SEM_SRVC_UTENTI_CASSA       0x1C

// Code di messaggi
#define KEY_MQUEUE_TABLE_SEATS          0x21
#define KEY_MQUEUE_UTENTI_PRIMI         0x22
#define KEY_MQUEUE_UTENTI_SECONDI       0x23
#define KEY_MQUEUE_UTENTI_CAFFE         0x24
#define KEY_MQUEUE_UTENTI_CASSA         0x25
#define KEY_MQUEUE_OPERATORI_PRIMI      0x26
#define KEY_MQUEUE_OPERATORI_SECONDI    0x27
#define KEY_MQUEUE_OPERATORI_CAFFE      0x28
#define KEY_MQUEUE_OPERATORI_CASSA      0x29

// -- SEGNALI PERSONALIZZATI --
#define SIG_FIGLIO_TERMINATO SIGUSR1

// -- MACRO PER UTENTI E OPERATORI --
// Valori percentuali probabilita'
#define PROB_PRENDI_CAFFE 70
#define PROB_VA_IN_PAUSA 30

// Macro per generare un probabilita'
#define GENERA_PROBABILITA(percent) (rand() % 100 < (percent))

// Tempo consumazione pasto MIN +/- PERCENTUALE
#define NUM_MIN_CONSUMAZIONE_PASTO 30
#define PERCENT_CONSUMAZIONE_PASTO 30

// tempo della pausa MIN +/- PERCENTUALE
#define NUM_MIN_PERIODO_PAUSA 15
#define PERCENT_PERIODO_PAUSA 30

// --- GESTIONE PARAMETRI AUSILIARI ---
typedef struct AuxParams {
    uint64_t n_nano_secs;
    int nof_table_seats;
    int nof_pause;
} AuxParams;

// --- UTILITA' CLOCK ---
typedef struct SimClock {
    uint64_t clock;
    int day;
    uint64_t n_nano_secs;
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
void sleep_ns(uint64_t ns);

// Funzione per semplificare gestione dei segnali
void handle_signal(int sig, void (*handler)(int));

// Funzione per rimuovere caratteri \n e \r da stringhe lette da file
void remove_crlf_from_line(char *line);

#endif //__UTILITY_H__
