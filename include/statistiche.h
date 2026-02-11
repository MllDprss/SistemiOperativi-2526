#ifndef __STATISTICHE_H__
#define __STATISTICHE_H__

#include <stdio.h>

// Enum per filtrare i campi statistici
typedef enum {
    STAT_UTENTI_SERVITI,
    STAT_UTENTI_NON_SERVITI,
    STAT_UTENTI_RINUNCIA,
    STAT_NUM_PIATTI_SERVITI,
    STAT_NUM_PIATTI_AVANZATI,
    STAT_TEMPO_MEDIO_STAZIONI,
    STAT_TEMPO_MEDIO_TIMBRATRICE,
    STAT_TEMPO_MEDIO_TAVOLI,
    STAT_NUM_OPERATORI_ATTIVI,
    STAT_NUM_PAUSE,
    STAT_RICAVO,
} CampoStat;

// Struct delle statistiche
typedef struct {
    /* ===== OPERATORI ===== */
    // Totali simulazione
    int num_operatori_attivi_tot;
    int num_pause_tot;

    // Giornalieri
    int num_operatori_attivi_day;
    int num_pause_day;

    /* ===== UTENTI ===== */
    // Totali
    int num_utenti_serviti_tot;     // Hanno ricevuto primo, secondo (1 o entrambi) e hanno mangiato
    int num_utenti_non_serviti_tot; // Non hanno ricevuto ne primo ne secondo
    int num_utenti_rinuncia_tot;    // Sono stati serviti ma non hanno mangiato

    // Giornalieri
    int num_utenti_serviti_day;
    int num_utenti_non_serviti_day;
    int num_utenti_rinuncia_day;

    /* ===== TEMPI MEDI DI ATTESA ===== */
    // Somme totali (per calcolare media finale)
    double tempo_medio_complessivo_tot;
    double tempo_medio_timbratrice_tot;
    double tempo_medio_primi_tot;
    double tempo_medio_secondi_tot;
    double tempo_medio_caffe_tot;
    double tempo_medio_cassa_tot;
    double tempo_medio_tavoli_tot;

    // Campioni totali
    int campioni_compl_tot;
    int campioni_timbr_tot;
    int campioni_primi_tot;
    int campioni_secondi_tot;
    int campioni_caffe_tot;
    int campioni_cassa_tot;
    int campioni_tavoli_tot;

    // Somme giornaliere (per calcolare media giornaliera)
    double tempo_medio_complessivo_day;
    double tempo_medio_timbratrice_day;
    double tempo_medio_primi_day;
    double tempo_medio_secondi_day;
    double tempo_medio_caffe_day;
    double tempo_medio_cassa_day;
    double tempo_medio_tavoli_day;

    // Campioni giornalieri
    int campioni_compl_day;
    int campioni_timbr_day;
    int campioni_primi_day;
    int campioni_secondi_day;
    int campioni_caffe_day;
    int campioni_cassa_day;
    int campioni_tavoli_day;

    /* ===== PIATTI SERVITI ===== */
    // Totali simulazione
    int num_piatti_serviti_tot;
    int num_primi_serviti_tot;
    int num_secondi_serviti_tot;
    int num_caffe_serviti_tot;

    // Giornalieri
    int num_piatti_serviti_day;
    int num_primi_serviti_day;
    int num_secondi_serviti_day;
    int num_caffe_serviti_day;

    /* ===== PIATTI AVANZATI ===== */
    // Totali simulazione
    int num_piatti_avanzati_tot;
    int num_primi_avanzati_tot;
    int num_secondi_avanzati_tot;
    int num_caffe_avanzati_tot;

    // Giornalieri
    int num_piatti_avanzati_day;
    int num_primi_avanzati_day;
    int num_secondi_avanzati_day;
    int num_caffe_avanzati_day;

    /* ===== RICAVI ===== */
    double ricavo_tot;
    double ricavo_day;

    /*// Contatori Servizi
    // Totali
    int num_servizi_primi_tot;
    int num_servizi_secondi_tot;
    int num_servizi_dolci_tot;
    int num_servizi_cassa_tot;
    // Giornalieri
    int num_servizi_primi_day;
    int num_servizi_secondi_day;
    int num_servizi_dolci_day;
    int num_servizi_cassa_day;*/
} Statistiche;

// Funzioni che operano sulle statistiche

// Esegue le operazioni di fine gionata sulle statistiche
// Aggiorna le statistiche totali, stampa le statistiche giornaliere e totali,
// scrive nel file csv le statistiche giornaliere e resetta le statistiche giornaliere
int operazioni_statistiche_fine_giornata(FILE *stream, const char *csv_name, Statistiche *stat, int day);

int operazioni_statistiche_fine_simulazione(FILE *stream, const char *csv_name, Statistiche *stat, int days);

// Inizializza il file csv delle statistiche scrivendo gli header
int inizializza_csv_statistiche(const char *filename);

#endif // __STATISTICHE_H__
