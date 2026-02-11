#include <statistiche.h>

#include <utility.h>

// Funzione che aggiorna i valori delle statistiche totali
static void aggiorna_statistiche_totali(Statistiche *stat) {
    /* ===== OPERATORI ===== */
    stat->num_operatori_attivi_tot += stat->num_operatori_attivi_day;
    stat->num_pause_tot += stat->num_pause_day;

    /* ===== UTENTI ===== */
    stat->num_utenti_serviti_tot += stat->num_utenti_serviti_day;
    stat->num_utenti_non_serviti_tot += stat->num_utenti_non_serviti_day;
    stat->num_utenti_rinuncia_tot += stat->num_utenti_rinuncia_day;

    /* ===== PIATTI SERVITI ===== */
    stat->num_piatti_serviti_tot += stat->num_piatti_serviti_day;
    stat->num_primi_serviti_tot += stat->num_primi_serviti_day;
    stat->num_secondi_serviti_tot += stat->num_secondi_serviti_day;
    stat->num_caffe_serviti_tot += stat->num_caffe_serviti_day;

    /* ===== PIATTI AVANZATI ===== */
    stat->num_piatti_avanzati_tot += stat->num_piatti_avanzati_day;
    stat->num_primi_avanzati_tot += stat->num_primi_avanzati_day;
    stat->num_secondi_avanzati_tot += stat->num_secondi_avanzati_day;

    /* ===== RICAVI ===== */
    stat->ricavo_tot += stat->ricavo_day;
}

// Funzione che resetta le statistiche giornaliere
static void resetta_statistiche_giornaliere(Statistiche *stat) {
    stat->num_operatori_attivi_day = 0;
    stat->num_pause_day = 0;

    stat->num_utenti_serviti_day = 0;
    stat->num_utenti_non_serviti_day = 0;
    stat->num_utenti_rinuncia_day = 0;

    stat->num_piatti_serviti_day = 0;
    stat->num_primi_serviti_day = 0;
    stat->num_secondi_serviti_day = 0;
    stat->num_caffe_serviti_day = 0;

    stat->num_piatti_avanzati_day = 0;
    stat->num_primi_avanzati_day = 0;
    stat->num_secondi_avanzati_day = 0;
    stat->num_caffe_avanzati_day = 0;

    stat->tempo_medio_complessivo_day = 0.0;
    stat->tempo_medio_timbratrice_day = 0.0;
    stat->tempo_medio_primi_day = 0.0;
    stat->tempo_medio_secondi_day = 0.0;
    stat->tempo_medio_caffe_day = 0.0;
    stat->tempo_medio_cassa_day = 0.0;
    stat->tempo_medio_tavoli_day = 0.0;

    stat->campioni_compl_day = 0;
    stat->campioni_timbr_day = 0;
    stat->campioni_primi_day = 0;
    stat->campioni_secondi_day = 0;
    stat->campioni_caffe_day = 0;
    stat->campioni_cassa_day = 0;
    stat->campioni_tavoli_day = 0;

    stat->ricavo_day = 0.0;
}

int operazioni_statistiche_fine_giornata(FILE *stream, const char *csv_name, Statistiche *stat, int day) {
    if(!stat || !csv_name || !stream || day <= 0) {
        return 0;
    }

    aggiorna_statistiche_totali(stat);

    // Calcola le medie giornaliere
    double media_compl_day = (stat->campioni_compl_day > 0) ? 
        stat->tempo_medio_complessivo_day / stat->campioni_compl_day : 0.0;
    double media_timbr_day = (stat->campioni_timbr_day > 0) ? 
        stat->tempo_medio_timbratrice_day / stat->campioni_timbr_day : 0.0;
    double media_primi_day = (stat->campioni_primi_day > 0) ? 
        stat->tempo_medio_primi_day / stat->campioni_primi_day : 0.0;
    double media_secondi_day = (stat->campioni_secondi_day > 0) ? 
        stat->tempo_medio_secondi_day / stat->campioni_secondi_day : 0.0;
    double media_caffe_day = (stat->campioni_caffe_day > 0) ? 
        stat->tempo_medio_caffe_day / stat->campioni_caffe_day : 0.0;
    double media_cassa_day = (stat->campioni_cassa_day > 0) ? 
        stat->tempo_medio_cassa_day / stat->campioni_cassa_day : 0.0;
    double media_tavoli_day = (stat->campioni_tavoli_day > 0) ? 
        stat->tempo_medio_tavoli_day / stat->campioni_tavoli_day : 0.0;

    // Calcola le medie totali
    double media_compl_tot = (stat->campioni_compl_tot > 0) ? 
        stat->tempo_medio_complessivo_tot / stat->campioni_compl_tot : 0.0;
    double media_timbr_tot = (stat->campioni_timbr_tot > 0) ? 
        stat->tempo_medio_timbratrice_tot / stat->campioni_timbr_tot : 0.0;
    double media_primi_tot = (stat->campioni_primi_tot > 0) ? 
        stat->tempo_medio_primi_tot / stat->campioni_primi_tot : 0.0;
    double media_secondi_tot = (stat->campioni_secondi_tot > 0) ? 
        stat->tempo_medio_secondi_tot / stat->campioni_secondi_tot : 0.0;
    double media_caffe_tot = (stat->campioni_caffe_tot > 0) ? 
        stat->tempo_medio_caffe_tot / stat->campioni_caffe_tot : 0.0;
    double media_cassa_tot = (stat->campioni_cassa_tot > 0) ? 
        stat->tempo_medio_cassa_tot / stat->campioni_cassa_tot : 0.0;
    double media_tavoli_tot = (stat->campioni_tavoli_tot > 0) ? 
        stat->tempo_medio_tavoli_tot / stat->campioni_tavoli_tot : 0.0;

    fprintf(stream, LOG_COLOR_YELLOW "\n============== STATISTICHE GIORNALIERE - GIORNO %3d ===============\n\n" LOG_COLOR_END, day);

    fprintf(stream, LOG_COLOR_YELLOW "------------------------ SEZIONE OPERATORI ------------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di OPERATORI attivi:                    %10d          \n"   LOG_COLOR_END, stat->num_operatori_attivi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero medio di PAUSE effettuate:              %10.1lf       \n"   LOG_COLOR_END, (double)stat->num_pause_day / stat->num_operatori_attivi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di OPERATORI attivi:             %10d          \n"   LOG_COLOR_END, stat->num_operatori_attivi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di PAUSE effettuate:             %10d          \n\n" LOG_COLOR_END, stat->num_pause_tot);

    fprintf(stream, LOG_COLOR_YELLOW "------------------------- SEZIONE UTENTI --------------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI serviti:                      %10d          \n"   LOG_COLOR_END, stat->num_utenti_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI non serviti:                  %10d          \n"   LOG_COLOR_END, stat->num_utenti_non_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI digiunanti:                   %10d          \n"   LOG_COLOR_END, stat->num_utenti_rinuncia_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di UTENTI serviti:               %10d          \n"   LOG_COLOR_END, stat->num_utenti_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di UTENTI non serviti:           %10d          \n"   LOG_COLOR_END, stat->num_utenti_non_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di UTENTI digiunanti:            %10d          \n\n" LOG_COLOR_END, stat->num_utenti_rinuncia_tot);

    fprintf(stream, LOG_COLOR_YELLOW "--------------------- SEZIONE TEMPI DI ATTESA ---------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa complessivo:             %10.1lf min   \n"   LOG_COLOR_END, media_compl_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TIMBRATRICE:             %10.1lf min   \n"   LOG_COLOR_END, media_timbr_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione PRIMI:          %10.1lf min   \n"   LOG_COLOR_END, media_primi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione SECONDI:        %10.1lf min   \n"   LOG_COLOR_END, media_secondi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CAFFE':         %10.1lf min   \n"   LOG_COLOR_END, media_caffe_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CASSA:          %10.1lf min   \n"   LOG_COLOR_END, media_cassa_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TAVOLI:                  %10.1lf min   \n"   LOG_COLOR_END, media_tavoli_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa complessivo:      %10.1lf min   \n"   LOG_COLOR_END, media_compl_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa TIMBRATRICE:      %10.1lf min   \n"   LOG_COLOR_END, media_timbr_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa stazione PRIMI:   %10.1lf min   \n"   LOG_COLOR_END, media_primi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa stazione SECONDI: %10.1lf min   \n"   LOG_COLOR_END, media_secondi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa stazione CAFFE':  %10.1lf min   \n"   LOG_COLOR_END, media_caffe_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa stazione CASSA:   %10.1lf min   \n"   LOG_COLOR_END, media_cassa_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio totale di attesa TAVOLI:           %10.1lf min   \n\n" LOG_COLOR_END, media_tavoli_tot);

    fprintf(stream, LOG_COLOR_YELLOW "------------------- SEZIONE PIATTI DISTRIBUITI --------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti distribuiti:                  %10d          \n"   LOG_COLOR_END, stat->num_piatti_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI distribuiti:                   %10d          \n"   LOG_COLOR_END, stat->num_primi_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI distribuiti:                 %10d          \n"   LOG_COLOR_END, stat->num_secondi_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' distribuiti:                  %10d          \n"   LOG_COLOR_END, stat->num_caffe_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di piatti distribuiti:           %10d          \n"   LOG_COLOR_END, stat->num_piatti_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di PRIMI distribuiti:            %10d          \n"   LOG_COLOR_END, stat->num_primi_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di SECONDI distribuiti:          %10d          \n"   LOG_COLOR_END, stat->num_secondi_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di CAFFE' distribuiti:           %10d          \n\n" LOG_COLOR_END, stat->num_caffe_serviti_tot);

    fprintf(stream, LOG_COLOR_YELLOW "-------------------- SEZIONE PIATTI AVANZATI: ---------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti avanzati:                     %10d          \n"   LOG_COLOR_END, stat->num_piatti_avanzati_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI avanzati:                      %10d          \n"   LOG_COLOR_END, stat->num_primi_avanzati_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI avanzati:                    %10d          \n"   LOG_COLOR_END, stat->num_secondi_avanzati_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' avanzati:                            N/A    \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di piatti avanzati:              %10d          \n"   LOG_COLOR_END, stat->num_piatti_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di PRIMI avanzati:               %10d          \n"   LOG_COLOR_END, stat->num_primi_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di SECONDI avanzati:             %10d          \n"   LOG_COLOR_END, stat->num_secondi_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di CAFFE' avanzati:                     N/A    \n\n" LOG_COLOR_END);

    fprintf(stream, LOG_COLOR_YELLOW "-------------------------- SEZIONE CASSA --------------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo giornaliero:                            %10.2lf $     \n"   LOG_COLOR_END, stat->ricavo_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo totale:                                 %10.2lf $     \n\n" LOG_COLOR_END, stat->ricavo_tot);

    FILE *csv = fopen(csv_name, "at");
    if(!csv) {
        return 0;
    }

    fprintf(
        csv,
        "GIORNO %d,%d,%.1lf,%d,%d,%d,%d,%d,%d,%d,%d,%.1lf,%.1lf,%.1lf,%.1lf,%.1lf,%.1lf,%.1lf,"
        "%.1lf,%.1lf,%.1lf,%.1lf,%.1lf,%.1lf,%.1lf,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,,%d,%d,%d,,%.2lf,%.2lf\n",
        day, stat->num_operatori_attivi_day, (double)stat->num_pause_day / stat->num_operatori_attivi_day,
        stat->num_operatori_attivi_tot, stat->num_pause_tot, stat->num_utenti_serviti_day,
        stat->num_utenti_non_serviti_day, stat->num_utenti_rinuncia_day, stat->num_utenti_serviti_tot,
        stat->num_utenti_non_serviti_tot, stat->num_utenti_rinuncia_tot, media_compl_day, media_timbr_day,
        media_primi_day, media_secondi_day, media_caffe_day, media_cassa_day, media_tavoli_day,
        media_compl_tot, media_timbr_tot, media_primi_tot, media_secondi_tot, media_caffe_tot,
        media_cassa_tot, media_tavoli_tot, stat->num_piatti_serviti_day, stat->num_primi_serviti_day,
        stat->num_secondi_serviti_day, stat->num_caffe_serviti_day, stat->num_piatti_serviti_tot, 
        stat->num_primi_serviti_tot, stat->num_secondi_serviti_tot, stat->num_caffe_serviti_tot,
        stat->num_piatti_avanzati_day, stat->num_primi_avanzati_day, stat->num_secondi_avanzati_day,
        stat->num_piatti_avanzati_tot, stat->num_primi_avanzati_tot, stat->num_secondi_avanzati_tot,
        stat->ricavo_day, stat->ricavo_tot
    );

    fclose(csv);

    resetta_statistiche_giornaliere(stat);

    return 1;
}

int operazioni_statistiche_fine_simulazione(FILE *stream, const char *csv_name, Statistiche *stat, int days) {
    if(!stat || !csv_name || !stream || days <= 0) {
        return 0;
    }

    // Calcola le medie totali
    double media_compl_tot = (stat->campioni_compl_tot > 0) ? 
        stat->tempo_medio_complessivo_tot / stat->campioni_compl_tot : 0.0;
    double media_timbr_tot = (stat->campioni_timbr_tot > 0) ? 
        stat->tempo_medio_timbratrice_tot / stat->campioni_timbr_tot : 0.0;
    double media_primi_tot = (stat->campioni_primi_tot > 0) ? 
        stat->tempo_medio_primi_tot / stat->campioni_primi_tot : 0.0;
    double media_secondi_tot = (stat->campioni_secondi_tot > 0) ? 
        stat->tempo_medio_secondi_tot / stat->campioni_secondi_tot : 0.0;
    double media_caffe_tot = (stat->campioni_caffe_tot > 0) ? 
        stat->tempo_medio_caffe_tot / stat->campioni_caffe_tot : 0.0;
    double media_cassa_tot = (stat->campioni_cassa_tot > 0) ? 
        stat->tempo_medio_cassa_tot / stat->campioni_cassa_tot : 0.0;
    double media_tavoli_tot = (stat->campioni_tavoli_tot > 0) ? 
        stat->tempo_medio_tavoli_tot / stat->campioni_tavoli_tot : 0.0;

    fprintf(stream, LOG_COLOR_YELLOW "\n============== STATISTICHE FINALI DELLA SIMULAZIONE ===============\n\n" LOG_COLOR_END);

    fprintf(stream, LOG_COLOR_YELLOW "------------------------ SEZIONE OPERATORI ------------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di OPERATORI attivi in media:           %10d          \n"   LOG_COLOR_END, stat->num_operatori_attivi_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PAUSE effettuate in media:           %10d          \n"   LOG_COLOR_END, stat->num_pause_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di OPERATORI attivi:             %10d          \n"   LOG_COLOR_END, stat->num_operatori_attivi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di PAUSE effettuate:             %10d          \n\n" LOG_COLOR_END, stat->num_pause_tot);

    fprintf(stream, LOG_COLOR_YELLOW "------------------------- SEZIONE UTENTI --------------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI serviti in media:             %10d          \n"   LOG_COLOR_END, stat->num_utenti_serviti_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI non serviti in media:         %10d          \n"   LOG_COLOR_END, stat->num_utenti_non_serviti_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI digiunanti in media:          %10d          \n"   LOG_COLOR_END, stat->num_utenti_rinuncia_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di UTENTI serviti:               %10d          \n"   LOG_COLOR_END, stat->num_utenti_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di UTENTI non serviti:           %10d          \n"   LOG_COLOR_END, stat->num_utenti_non_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di UTENTI digiunanti:            %10d          \n\n" LOG_COLOR_END, stat->num_utenti_rinuncia_tot);

    fprintf(stream, LOG_COLOR_YELLOW "--------------------- SEZIONE TEMPI DI ATTESA ---------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa complessivo:             %10.1lf min   \n"   LOG_COLOR_END, media_compl_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TIMBRATRICE:             %10.1lf min   \n"   LOG_COLOR_END, media_timbr_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione PRIMI:          %10.1lf min   \n"   LOG_COLOR_END, media_primi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione SECONDI:        %10.1lf min   \n"   LOG_COLOR_END, media_secondi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CAFFE':         %10.1lf min   \n"   LOG_COLOR_END, media_caffe_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CASSA:          %10.1lf min   \n"   LOG_COLOR_END, media_cassa_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TAVOLI:                  %10.1lf min   \n\n" LOG_COLOR_END, media_tavoli_tot);

    fprintf(stream, LOG_COLOR_YELLOW "------------------- SEZIONE PIATTI DISTRIBUITI --------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti distribuiti in media:         %10d          \n"   LOG_COLOR_END, stat->num_piatti_serviti_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI distribuiti in media:          %10d          \n"   LOG_COLOR_END, stat->num_primi_serviti_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI distribuiti in media:        %10d          \n"   LOG_COLOR_END, stat->num_secondi_serviti_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' distribuiti in media:         %10d          \n"   LOG_COLOR_END, stat->num_caffe_serviti_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di piatti distribuiti:           %10d          \n"   LOG_COLOR_END, stat->num_piatti_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di PRIMI distribuiti:            %10d          \n"   LOG_COLOR_END, stat->num_primi_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di SECONDI distribuiti:          %10d          \n"   LOG_COLOR_END, stat->num_secondi_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di CAFFE' distribuiti:           %10d          \n\n" LOG_COLOR_END, stat->num_caffe_serviti_tot);

    fprintf(stream, LOG_COLOR_YELLOW "-------------------- SEZIONE PIATTI AVANZATI: ---------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti avanzati in media:            %10d          \n"   LOG_COLOR_END, stat->num_piatti_avanzati_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI avanzati in media:             %10d          \n"   LOG_COLOR_END, stat->num_primi_avanzati_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI avanzati in media:           %10d          \n"   LOG_COLOR_END, stat->num_secondi_avanzati_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' avanzati in media:                   N/A    \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di piatti avanzati:              %10d          \n"   LOG_COLOR_END, stat->num_piatti_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di PRIMI avanzati:               %10d          \n"   LOG_COLOR_END, stat->num_primi_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di SECONDI avanzati:             %10d          \n"   LOG_COLOR_END, stat->num_secondi_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero totale di CAFFE' avanzati:                     N/A    \n\n" LOG_COLOR_END);

    fprintf(stream, LOG_COLOR_YELLOW "-------------------------- SEZIONE CASSA --------------------------\n" LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo medio giornaliero:                      %10.2lf $     \n"   LOG_COLOR_END, stat->ricavo_tot / days);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo totale:                                 %10.2lf $     \n\n" LOG_COLOR_END, stat->ricavo_tot);

    FILE *csv = fopen(csv_name, "at");
    if(!csv) {
        return 0;
    }

    fprintf(
        csv,
        "FINALE,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,,,,,,,,%lf,%lf,%lf,%lf,%lf,%lf,%lf,"
        "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,,%d,%d,%d,,%.2lf,%.2lf\n",
        stat->num_operatori_attivi_tot / days, stat->num_pause_tot / days,
        stat->num_operatori_attivi_tot, stat->num_pause_tot, stat->num_utenti_serviti_tot / days,
        stat->num_utenti_non_serviti_tot / days, stat->num_utenti_rinuncia_tot / days, stat->num_utenti_serviti_tot,
        stat->num_utenti_non_serviti_tot, stat->num_utenti_rinuncia_tot,
        media_compl_tot, media_timbr_tot, media_primi_tot, media_secondi_tot, media_caffe_tot,
        media_cassa_tot, media_tavoli_tot, stat->num_piatti_serviti_tot / days, stat->num_primi_serviti_tot / days,
        stat->num_secondi_serviti_tot / days, stat->num_caffe_serviti_tot / days, stat->num_piatti_serviti_tot, 
        stat->num_primi_serviti_tot, stat->num_secondi_serviti_tot, stat->num_caffe_serviti_tot,
        stat->num_piatti_avanzati_tot / days, stat->num_primi_avanzati_tot / days, stat->num_secondi_avanzati_tot / days,
        stat->num_piatti_avanzati_tot, stat->num_primi_avanzati_tot, stat->num_secondi_avanzati_tot,
        stat->ricavo_tot / days, stat->ricavo_tot
    );

    fclose(csv);

    return 1;
}

int inizializza_csv_statistiche(const char *filename) {
    FILE *csv = fopen(filename, "wt");

    if(!csv) {
        return 0;
    }

    fprintf(
        csv,
        "TIPO,nr_operatori_attivi,nr_avg_pause,nr_operatori_attivi_tot,nr_pause_tot,"
        "nr_utenti_serviti,nr_utenti_non_serviti,nr_utenti_digiunanti,"
        "nr_utenti_serviti_tot,nr_utenti_non_serviti_tot,nr_utenti_digiunanti_tot,"
        "t_wt_avg_complessivo,t_wt_avg_timbratrice,t_wt_avg_primi,"
        "t_wt_avg_secondi,t_wt_avg_caffe,t_wt_avg_cassa,t_wt_avg_tavoli,"
        "t_wt_avg_complessivo_tot,t_wt_avg_timbratrice_tot,t_wt_avg_primi_tot,"
        "t_wt_avg_secondi_tot,t_wt_avg_caffe_tot,t_wt_avg_cassa_tot,t_wt_avg_tavoli_tot,"
        "nr_piatti_serviti,nr_primi_serviti,nr_secondi_serviti,nr_caffe_serviti,"
        "nr_piatti_serviti_tot,nr_primi_serviti_tot,nr_secondi_serviti_tot,nr_caffe_serviti_tot,"
        "nr_piatti_avanzati,nr_primi_avanzati,nr_secondi_avanzati,nr_caffe_avanzati,"
        "nr_piatti_avanzati_tot,nr_primi_avanzati_tot,nr_secondi_avanzati_tot,nr_caffe_avanzati_tot,"
        "ricavo,ricavo_tot\n"
    );

    fclose(csv);

    return 1;
}
