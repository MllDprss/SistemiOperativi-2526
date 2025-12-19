#ifndef __UTILITY_H__
#define __UTILITY_H__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <errno.h>
#include <unistd.h>

#include <sys/signal.h>
#include <sys/wait.h>


// --- MACRO GLOBALI ---
// Lunghezza massima di una linea nel file .conf
#define MAX_LINE_LEN 256

// Valore timeout (secondi) per sem_wait_zero()
#define TIMEOUT_VALUE_SEM 5

// Macro per numero di argomenti per ogni processo
#define ARG_COUNT_RESPONSABILE_MENSA 4
#define ARG_COUNT_OPERATORE 3
#define ARG_COUNT_UTENTE 2

// Macro per i colori dei log
#ifdef LOG_COLOR
#define LOG_COLOR_END "\033[0m"
#define LOG_COLOR_GREEN "\033[0;32m"
#define LOG_COLOR_YELLOW "\033[0;33m"
#define LOG_COLOR_RED "\033[0;31m"
#else
#define LOG_COLOR_END ""
#define LOG_COLOR_GREEN ""
#define LOG_COLOR_YELLOW ""
#define LOG_COLOR_RED ""
#endif // LOG_COLOR

// Macro per il logging su console
#define LOG(process, fmt, ...) printf(LOG_COLOR_GREEN " [%d] " process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_WARNING(process, fmt, ...) printf(LOG_COLOR_YELLOW " [%d] " process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)
#define LOG_ERROR(process, fmt, ...) fprintf(stderr, LOG_COLOR_RED " [%d] " process ": " fmt "\n" LOG_COLOR_END, getpid(), ##__VA_ARGS__)

// Macro per verificare se due stringhe sono uguali
#define equals(str1, str2) (strcmp(str1, str2) == 0)

// -- IDENTIFICATORI RISORSE IPC PER ftok() --
#define ID_SEM_CTRL_OPERATORI   0x01
#define ID_SEM_CTRL_UTENTI      0x02
#define ID_SEM_WK_SEATS_PRIMI   0x03
#define ID_SEM_WK_SEATS_SECONDI 0x04
#define ID_SEM_WK_SEATS_COFFEE  0x05
#define ID_SEM_WK_SEATS_CASSA   0x06
#define ID_SHMEM_PARAMS         0x07
#define ID_SHMEM_STAT           0x08
#define ID_SHMEM_MENU           0x09

// -- SEGNALI PERSONALIZZATI --
#define SIGSTARTSIM SIGUSR1


// --- UTILITÀ PARAMETRI ---
// Struct dei parametri
typedef struct {
    int SIM_DURATION;
    int N_NANO_SECS;
    int OVERLOAD_THRESHOLD;

    int NOF_WORKERS;
    int NOF_USERS;
    int NOF_WK_SEATS_PRIMI;
    int NOF_WK_SEATS_SECONDI;
    int NOF_WK_SEATS_COFFEE;
    int NOF_WK_SEATS_CASSA;
    int NOF_TABLE_SEATS;
    int NOF_PAUSE;

    int AVG_SRVC_PRIMI;
    int AVG_SRVC_SECONDI;
    int AVG_SRVC_COFFEE;
    int AVG_SRVC_CASSA;

    int AVG_REFILL_PRIMI;
    int MAX_PORZIONI_PRIMI;

    int AVG_REFILL_SECONDI;
    int MAX_PORZIONI_SECONDI;

    double PRICE_PRIMI;
    double PRICE_SECONDI;
    double PRICE_COFFEE;
} ParametriSim;


// --- UTILITÀ STATISTICHE ---
// Struct delle statistiche
typedef struct {
    // Utenti serviti e non serviti in totale
    int num_utenti_serviti_tot;
    int num_utenti_non_serviti_tot;
    int num_utenti_serviti_avg_day;
    int num_utenti_non_serviti_avg_day;
    // Piatti serviti in totale
    int num_piatti_tot;
    int num_primi_piatti_tot;
    int num_secondi_piatti_tot;
    int num_dolci_tot;
    // Piatti avanzati in totale
    int num_piatti_avanzati_tot;
    int num_primi_piatti_avanzati_tot;
    int num_secondi_piatti_avanzati_tot;
    int num_dolci_avanzati_tot;
    // Piatti distribuiti in media al giorno
    int num_piatti_avg_day;
    int num_primi_piatti_avg_day;
    int num_secondi_piatti_avg_day;
    int num_dolci_avg_day;
    // Piatti avanzati in media al giorno
    int num_piatti_avanzati_avg_day;
    int num_primi_piatti_avanzati_avg_day;
    int num_secondi_piatti_avanzati_avg_day;
    int num_dolci_avanzati_avg_day;
    // Tempo medio di attesa degli utenti totale
    double tempo_attesa_medio_tot;
    double tempo_attesa_medio_primi_tot;
    double tempo_attesa_medio_secondi_tot;
    double tempo_attesa_medio_dolci_tot;
    // Tempo medio di attesa degli utenti al giorno
    double tempo_attesa_medio_avg_day;
    double tempo_attesa_medio_primi_avg_day;
    double tempo_attesa_medio_secondi_avg_day;
    double tempo_attesa_medio_dolci_avg_day;
    // Operatori
    int num_operatori_attivi_day;
    int num_operatori_attivi_tot;
    // Pause
    int num_pause_day;
    int num_pause_tot;
    // Incasso
    double incasso_day;
    double incasso_tot;
    double incasso_day_avg;
} Statistiche;

// Funzioni che operano sulle statistiche
void inizializzazione_statistiche(Statistiche *stats);
void aggiornamento_statistiche(Statistiche *stat);
void azzeramento_statistiche_giornaliere(Statistiche *stat);
void stampa_statistiche(Statistiche *stat, FILE *file_stat);


// --- UTILITÀ GENERALI ---
// Funzioni per convertire stringhe in numeri interi/reali
int string_to_int(const char *s, int *i);
int string_to_real(const char *s, double *d);

// Funzione per generare un numero casuale nell'intervallo (%) del valore specificato
int genera_valore_intervallo(int val, int percent);

#endif //__UTILITY_H__
