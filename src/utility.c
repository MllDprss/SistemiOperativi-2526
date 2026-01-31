#define _GNU_SOURCE

#include <utility.h>

// Confronta il clock corrente con un orario specifico (hh:mm)
// Ritorna: -1 se clock < hh:mm, 0 se uguale, 1 se clock > hh:mm
int compare_clock_time(const SimClock *clock, int hh, int mm) {
    if(!clock) {
        return 0;
    }

    // Converti hh:mm in nanosecondi dalla mezzanotte
    time_t target_time = (hh * 60 + mm) * clock->ns_in_min;

    if(clock->clock > target_time) {
        return 1;
    } else if(clock->clock < target_time) {
        return -1;
    }

    return 0;
}

// Verifica se il clock è in un range temporale e se è multiplo di mm minuti
// mm: controllo multiplo di minuti (es: ogni 10 minuti)
// shh:smm - ehh:emm: range orario di inizio e fine
int in_range_clock_time(const SimClock *clock, int mm, int shh, int smm, int ehh, int emm) {
    if(!clock) {
        return 0;
    }

    // Verifica se siamo nel range orario
    if(compare_clock_time(clock, shh, smm) < 0 || compare_clock_time(clock, ehh, emm) > 0) {
        return 0;
    }

    // Verifica se siamo su un multiplo di mm minuti
    time_t minutes_from_midnight = clock->clock / clock->ns_in_min;
    return (minutes_from_midnight % mm) == 0;
}

// Avanza il clock di un minuto simulato, gestendo il cambio giorno
void step_clock_time(SimClock *clock) {
    if(!clock) {
        return;
    }

    // Dormi per il tempo necessario
    sleep_ns(clock->ns_in_min);

    // Incrementa il clock di un minuto
    clock->clock += clock->ns_in_min;

    // Gestisci il cambio giorno (24 ore = 1440 minuti)
    time_t nanoseconds_per_day = 24 * 60 * clock->ns_in_min;
    if(clock->clock >= nanoseconds_per_day) {
        clock->clock = clock->clock % nanoseconds_per_day;
        clock->day++;
    }
}

int get_clock_minutes(const SimClock *clock) {
    if(!clock) {
        return -1;
    }

    return (clock->clock / clock->ns_in_min) % 60;
}

int get_clock_hours(const SimClock *clock) {
    if(!clock) {
        return -1;
    }

    return (clock->clock / (clock->ns_in_min * 60)) % 24;
}

void inizializzazione_statistiche(Statistiche *stat){
    if(!stat) {
        return;
    }

    stat->num_utenti_serviti_tot = 0;
    stat->num_utenti_non_serviti_tot = 0;
    stat->num_utenti_serviti_day = 0;
    stat->num_utenti_non_serviti_day = 0;
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_tot = 0;
    stat->num_primi_piatti_tot = 0;
    stat->num_secondi_piatti_tot = 0;
    stat->num_dolci_tot = 0;

    stat->num_piatti_day = 0;
    stat->num_primi_piatti_day = 0;
    stat->num_secondi_piatti_day = 0;
    stat->num_dolci_day = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_tot = 0;
    stat->num_primi_piatti_avanzati_tot = 0;
    stat->num_secondi_piatti_avanzati_tot = 0;
    stat->num_dolci_avanzati_tot = 0;

    stat->num_piatti_avanzati_day = 0;
    stat->num_primi_piatti_avanzati_day = 0;
    stat->num_secondi_piatti_avanzati_day = 0;
    stat->num_dolci_avanzati_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

    stat->tempo_attesa_totale = 0.0;
    stat->tempo_attesa_primi_totale = 0.0;
    stat->tempo_attesa_secondi_totale = 0.0;
    stat->tempo_attesa_dolci_totale = 0.0;
    stat->tempo_attesa_cassa_totale = 0.0;
    
    stat->tempo_attesa_day = 0.0;
    stat->tempo_attesa_primi_day = 0.0;
    stat->tempo_attesa_secondi_day = 0.0;
    stat->tempo_attesa_dolci_day = 0.0;
    stat->tempo_attesa_cassa_day = 0.0;

    stat->num_servizi_primi_tot = 0;
    stat->num_servizi_secondi_tot = 0;
    stat->num_servizi_dolci_tot = 0;
    stat->num_servizi_cassa_tot = 0;
    
    stat->num_servizi_primi_day = 0;
    stat->num_servizi_secondi_day = 0;
    stat->num_servizi_dolci_day = 0;
    stat->num_servizi_cassa_day = 0;

    stat->tempo_attesa_medio_tot = 0.0;
    stat->tempo_attesa_medio_primi_tot = 0.0;
    stat->tempo_attesa_medio_secondi_tot = 0.0;
    stat->tempo_attesa_medio_dolci_tot = 0.0;
    stat->tempo_attesa_medio_avg_day = 0.0;
    stat->tempo_attesa_medio_primi_avg_day = 0.0;
    stat->tempo_attesa_medio_secondi_avg_day = 0.0;
    stat->tempo_attesa_medio_dolci_avg_day = 0.0;

    stat->num_operatori_attivi_day = 0;
    stat->num_operatori_attivi_tot = 0;
    stat->num_pause_day = 0;
    stat->num_pause_tot = 0;

    stat->incasso_day = 0.0;
    stat->incasso_tot = 0.0;
    stat->incasso_day_avg = 0.0;
}

void aggiorna_statistiche_fine_giornata(Statistiche *stat, int giorno_corrente) {
    if(!stat && giorno_corrente > 0) {
        return;
    }
    // Serve fare qualcosa qui?
}

void azzeramento_statistiche_giornaliere(Statistiche *stat){
    if(!stat) {
        return;
    }

    stat->num_utenti_serviti_day = 0;
    stat->num_utenti_non_serviti_day = 0;

    stat->num_piatti_day = 0;
    stat->num_primi_piatti_day = 0;
    stat->num_secondi_piatti_day = 0;
    stat->num_dolci_day = 0;

    stat->num_piatti_avanzati_day = 0;
    stat->num_primi_piatti_avanzati_day = 0;
    stat->num_secondi_piatti_avanzati_day = 0;
    stat->num_dolci_avanzati_day = 0;
    
    stat->tempo_attesa_day = 0.0;
    stat->tempo_attesa_primi_day = 0.0;
    stat->tempo_attesa_secondi_day = 0.0;
    stat->tempo_attesa_dolci_day = 0.0;
    stat->tempo_attesa_cassa_day = 0.0;
    
    stat->num_servizi_primi_day = 0;
    stat->num_servizi_secondi_day = 0;
    stat->num_servizi_dolci_day = 0;
    stat->num_servizi_cassa_day = 0;

    stat->num_operatori_attivi_day = 0;
    stat->num_pause_day = 0;

    stat->incasso_day = 0.0;
}

void stampa_statistiche_giornaliere(const Statistiche *stat, int giorno){
    if(!stat || giorno <= 0) {
        return;
    }
    /*

    printf("\n");
    printf("========================================\n");
    printf("    STATISTICHE GIORNO %d\n", giorno);
    printf("========================================\n\n");

    printf("--- UTENTI ---\n");
    printf("  Utenti serviti:      %d\n", stat->num_utenti_serviti_day);
    printf("  Utenti non serviti:  %d\n", stat->num_utenti_non_serviti_day);
    printf("\n");

    printf("--- PIATTI DISTRIBUITI ---\n");
    printf("  Totali:              %d\n", stat->num_piatti_day);
    printf("  Primi:               %d\n", stat->num_primi_piatti_day);
    printf("  Secondi:             %d\n", stat->num_secondi_piatti_day);
    printf("  Dolci/Caffe':        %d\n", stat->num_dolci_day);
    printf("\n");

    printf("--- TEMPI DI ATTESA MEDI (OGGI) ---\n");
    double avg_day = (stat->num_utenti_serviti_day > 0) ? (stat->tempo_attesa_day / stat->num_utenti_serviti_day) : 0.0;
    double avg_primi = (stat->num_servizi_primi_day > 0) ? (stat->tempo_attesa_primi_day / stat->num_servizi_primi_day) : 0.0;
    double avg_secondi = (stat->num_servizi_secondi_day > 0) ? (stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day) : 0.0;
    double avg_dolci = (stat->num_servizi_dolci_day > 0) ? (stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day) : 0.0;
    double avg_cassa = (stat->num_servizi_cassa_day > 0) ? (stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day) : 0.0;

    printf("  Complessivo:         %.6f s\n", avg_day);
    printf("  Primi:               %.6f s\n", avg_primi);
    printf("  Secondi:             %.6f s\n", avg_secondi);
    printf("  Dolci:               %.6f s\n", avg_dolci);
    printf("  Cassa:               %.6f s\n", avg_cassa);
    printf("\n");

    printf("--- PIATTI AVANZATI ---\n");
    printf("  Totali:              %d\n", stat->num_piatti_avanzati_day);
    printf("  Primi:               %d\n", stat->num_primi_piatti_avanzati_day);
    printf("  Secondi:             %d\n", stat->num_secondi_piatti_avanzati_day);
    printf("  Dolci:               %d\n", stat->num_dolci_avanzati_day);
    printf("\n");

    printf("--- OPERATORI ---\n");
    printf("  Operatori attivi:    %d\n", stat->num_operatori_attivi_day);
    printf("  Pause effettuate:    %d\n", stat->num_pause_day);
    printf("\n");

    printf("--- INCASSO ---\n");
    printf("  Incasso giornaliero: %.2f EUR\n", stat->incasso_day);
    printf("\n");*/
}

void stampa_statistiche_finali(const Statistiche *stat, int giorni_totali){
    if(!stat || giorni_totali <= 0) {
        return;
    }
    /*
    printf("\n");
    printf("========================================\n");
    printf("    STATISTICHE FINALI SIMULAZIONE\n");
    printf("========================================\n\n");

    printf("--- UTENTI (TOTALI) ---\n");
    printf("  Utenti serviti:                 %d\n", stat->num_utenti_serviti_tot);
    printf("  Utenti non serviti:             %d\n", stat->num_utenti_non_serviti_tot);
    printf("\n");

    printf("--- UTENTI (MEDIA GIORNALIERA) ---\n");
    printf("  Utenti serviti:                 %.2f\n", (double)stat->num_utenti_serviti_tot / giorni_totali);
    printf("  Utenti non serviti:             %.2f\n", (double)stat->num_utenti_non_serviti_tot / giorni_totali);
    printf("\n");

    printf("--- TEMPI DI ATTESA MEDI (TUTTA LA SIMULAZIONE) ---\n");
    double avg_tot = (stat->num_utenti_serviti_tot > 0) ? (stat->tempo_attesa_totale / stat->num_utenti_serviti_tot) : 0.0;
    double avg_primi = (stat->num_servizi_primi_tot > 0) ? (stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot) : 0.0;
    double avg_secondi = (stat->num_servizi_secondi_tot > 0) ? (stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot) : 0.0;
    double avg_dolci = (stat->num_servizi_dolci_tot > 0) ? (stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot) : 0.0;
    double avg_cassa = (stat->num_servizi_cassa_tot > 0) ? (stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot) : 0.0;

    printf("  Complessivo:                    %.6f s\n", avg_tot);
    printf("  Stazione PRIMI:                 %.6f s\n", avg_primi);
    printf("  Stazione SECONDI:               %.6f s\n", avg_secondi);
    printf("  Stazione DESSERT:               %.6f s\n", avg_dolci);
    printf("  Stazione CASSA:                 %.6f s\n", avg_cassa);
    printf("\n");

    printf("--- PIATTI DISTRIBUITI (TOTALI) ---\n");
    printf("  Totali:                         %d\n", stat->num_piatti_tot);
    printf("  Primi:                          %d\n", stat->num_primi_piatti_tot);
    printf("  Secondi:                        %d\n", stat->num_secondi_piatti_tot);
    printf("  Dolci/Caffe':                   %d\n", stat->num_dolci_tot);
    printf("\n");

    printf("--- PIATTI AVANZATI (TOTALI) ---\n");
    printf("  Totali:                         %d\n", stat->num_piatti_avanzati_tot);
    printf("  Primi:                          %d\n", stat->num_primi_piatti_avanzati_tot);
    printf("  Secondi:                        %d\n", stat->num_secondi_piatti_avanzati_tot);
    printf("  Dolci:                          %d\n", stat->num_dolci_avanzati_tot);
    printf("\n");

    printf("--- OPERATORI ---\n");
    printf("  Operatori attivi (totali):      %d\n", stat->num_operatori_attivi_tot);
    printf("  Pause totali:                   %d\n", stat->num_pause_tot);
    printf("  Pause medie giornaliere:        %.2f\n", (double)stat->num_pause_tot / giorni_totali);
    printf("\n");

    printf("--- INCASSO ---\n");
    printf("  Incasso totale:                 %.2f EUR\n", stat->incasso_tot);
    printf("  Incasso medio giornaliero:      %.2f EUR\n", stat->incasso_tot / giorni_totali);
    printf("\n");*/
}

void inizializza_file_output(const char *filename) {
    FILE *f = fopen(filename, "w"); // cancella il contenuto precedente
    if (f == NULL) {
        perror("Errore creazione file output");
        return;
    }
    fprintf(f, "--- LOG SIMULAZIONE MENSA ---\n");
    fclose(f);
}

void salva_statistiche_giornaliere_txt(const char *filename, const Statistiche *stat, int giorno) {
    if (!stat) return;

    FILE *f = fopen(filename, "a"); // scrive in coda
    if (f == NULL) return;

    fprintf(f, "\n");
    fprintf(f, "========================================\n");
    fprintf(f, "    STATISTICHE GIORNO %d\n", giorno);
    fprintf(f, "========================================\n\n");

    fprintf(f, "--- UTENTI ---\n");
    fprintf(f, "  Utenti serviti:      %d\n", stat->num_utenti_serviti_day);
    fprintf(f, "  Utenti non serviti:  %d\n", stat->num_utenti_non_serviti_day);
    fprintf(f, "\n");

    fprintf(f, "--- PIATTI DISTRIBUITI ---\n");
    fprintf(f, "  Totali:              %d\n", stat->num_piatti_day);
    fprintf(f, "  Primi:               %d\n", stat->num_primi_piatti_day);
    fprintf(f, "  Secondi:             %d\n", stat->num_secondi_piatti_day);
    fprintf(f, "  Dolci/Caffe':        %d\n", stat->num_dolci_day);
    fprintf(f, "\n");

    fprintf(f, "--- TEMPI DI ATTESA MEDI (OGGI) ---\n");
    double avg_day = (stat->num_utenti_serviti_day > 0) ? (stat->tempo_attesa_day / stat->num_utenti_serviti_day) : 0.0;
    double avg_primi = (stat->num_servizi_primi_day > 0) ? (stat->tempo_attesa_primi_day / stat->num_servizi_primi_day) : 0.0;
    double avg_secondi = (stat->num_servizi_secondi_day > 0) ? (stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day) : 0.0;
    double avg_dolci = (stat->num_servizi_dolci_day > 0) ? (stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day) : 0.0;
    double avg_cassa = (stat->num_servizi_cassa_day > 0) ? (stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day) : 0.0;

    fprintf(f, "  Complessivo:         %.6f s\n", avg_day);
    fprintf(f, "  Primi:               %.6f s\n", avg_primi);
    fprintf(f, "  Secondi:             %.6f s\n", avg_secondi);
    fprintf(f, "  Dolci:               %.6f s\n", avg_dolci);
    fprintf(f, "  Cassa:               %.6f s\n", avg_cassa);
    fprintf(f, "\n");

    fprintf(f, "--- PIATTI AVANZATI ---\n");
    fprintf(f, "  Totali:              %d\n", stat->num_piatti_avanzati_day);
    fprintf(f, "  Primi:               %d\n", stat->num_primi_piatti_avanzati_day);
    fprintf(f, "  Secondi:             %d\n", stat->num_secondi_piatti_avanzati_day);
    fprintf(f, "  Dolci:               %d\n", stat->num_dolci_avanzati_day);
    fprintf(f, "\n");

    fprintf(f, "--- OPERATORI ---\n");
    fprintf(f, "  Operatori attivi:    %d\n", stat->num_operatori_attivi_day);
    fprintf(f, "  Pause effettuate:    %d\n", stat->num_pause_day);
    fprintf(f, "\n");

    fprintf(f, "--- INCASSO ---\n");
    fprintf(f, "  Incasso giornaliero: %.2f EUR\n", stat->incasso_day);
    fprintf(f, "\n");

    fclose(f);
}

void salva_statistiche_finali_txt(const char *filename, const Statistiche *stat, int giorni_totali) {
    if (!stat || giorni_totali <= 0) return;

    FILE *f = fopen(filename, "a");
    if (f == NULL) return;

    fprintf(f, "\n");
    fprintf(f, "========================================\n");
    fprintf(f, "    STATISTICHE FINALI SIMULAZIONE\n");
    fprintf(f, "========================================\n\n");

    fprintf(f, "--- UTENTI (TOTALI) ---\n");
    fprintf(f, "  Utenti serviti:                 %d\n", stat->num_utenti_serviti_tot);
    fprintf(f, "  Utenti non serviti:             %d\n", stat->num_utenti_non_serviti_tot);
    fprintf(f, "\n");

    fprintf(f, "--- UTENTI (MEDIA GIORNALIERA) ---\n");
    fprintf(f, "  Utenti serviti:                 %.2f\n", (double)stat->num_utenti_serviti_tot / giorni_totali);
    fprintf(f, "  Utenti non serviti:             %.2f\n", (double)stat->num_utenti_non_serviti_tot / giorni_totali);
    fprintf(f, "\n");

    fprintf(f, "--- TEMPI DI ATTESA MEDI (TUTTA LA SIMULAZIONE) ---\n");
    
    double avg_tot = (stat->num_utenti_serviti_tot > 0) ? (stat->tempo_attesa_totale / stat->num_utenti_serviti_tot) : 0.0;
    double avg_primi = (stat->num_servizi_primi_tot > 0) ? (stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot) : 0.0;
    double avg_secondi = (stat->num_servizi_secondi_tot > 0) ? (stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot) : 0.0;
    double avg_dolci = (stat->num_servizi_dolci_tot > 0) ? (stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot) : 0.0;
    double avg_cassa = (stat->num_servizi_cassa_tot > 0) ? (stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot) : 0.0;

    fprintf(f, "  Complessivo:                    %.6f s\n", avg_tot);
    fprintf(f, "  Stazione PRIMI:                 %.6f s\n", avg_primi);
    fprintf(f, "  Stazione SECONDI:               %.6f s\n", avg_secondi);
    fprintf(f, "  Stazione DESSERT:               %.6f s\n", avg_dolci);
    fprintf(f, "  Stazione CASSA:                 %.6f s\n", avg_cassa);
    fprintf(f, "\n");

    fprintf(f, "--- PIATTI DISTRIBUITI (TOTALI) ---\n");
    fprintf(f, "  Totali:                         %d\n", stat->num_piatti_tot);
    fprintf(f, "  Primi:                          %d\n", stat->num_primi_piatti_tot);
    fprintf(f, "  Secondi:                        %d\n", stat->num_secondi_piatti_tot);
    fprintf(f, "  Dolci/Caffe':                   %d\n", stat->num_dolci_tot);
    fprintf(f, "\n");

    fprintf(f, "--- PIATTI AVANZATI (TOTALI) ---\n");
    fprintf(f, "  Totali:                         %d\n", stat->num_piatti_avanzati_tot);
    fprintf(f, "  Primi:                          %d\n", stat->num_primi_piatti_avanzati_tot);
    fprintf(f, "  Secondi:                        %d\n", stat->num_secondi_piatti_avanzati_tot);
    fprintf(f, "  Dolci:                          %d\n", stat->num_dolci_avanzati_tot);
    fprintf(f, "\n");

    fprintf(f, "--- OPERATORI ---\n");
    fprintf(f, "  Operatori attivi (totali):      %d\n", stat->num_operatori_attivi_tot);
    fprintf(f, "  Pause totali:                   %d\n", stat->num_pause_tot);
    fprintf(f, "  Pause medie giornaliere:        %.2f\n", (double)stat->num_pause_tot / giorni_totali);
    fprintf(f, "\n");

    fprintf(f, "--- INCASSO ---\n");
    fprintf(f, "  Incasso totale:                 %.2f EUR\n", stat->incasso_tot);
    fprintf(f, "  Incasso medio giornaliero:      %.2f EUR\n", stat->incasso_tot / giorni_totali);
    fprintf(f, "\n");

    fclose(f);
}

void inizializza_file_output_csv(const char *filename){
    FILE *f = fopen(filename, "w"); // non c'è bisogno del controllo per l'intestazione perchè apro in w
    if (f == NULL) return;

    fprintf(f, "Giorno,UtentiServiti,UtentiNonServiti,"
               "PiattiTot,Primi,Secondi,Dolci,"
               "AttesaMediaTot,AttesaPrimi,AttesaSecondi,AttesaDolci,AttesaCassa,"
               "AvanziTot,AvanziPrimi,AvanziSecondi,AvanziDolci,"
               "OperatoriAttivi,Pause,"
               "Incasso\n");

    fclose(f);
}

void salva_statistiche_giornaliere_csv(const char *filename, const Statistiche *stat, int giorno) {
    if (!stat) return;

    FILE *f = fopen(filename, "a");
    if (f == NULL) return;
    

    double avg_day = (stat->num_utenti_serviti_day > 0) ? (stat->tempo_attesa_day / stat->num_utenti_serviti_day) : 0.0;
    double avg_primi = (stat->num_servizi_primi_day > 0) ? (stat->tempo_attesa_primi_day / stat->num_servizi_primi_day) : 0.0;
    double avg_secondi = (stat->num_servizi_secondi_day > 0) ? (stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day) : 0.0;
    double avg_dolci = (stat->num_servizi_dolci_day > 0) ? (stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day) : 0.0;
    double avg_cassa = (stat->num_servizi_cassa_day > 0) ? (stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day) : 0.0;

    // Scrittura dei dati in una singola riga
    fprintf(f, "%d,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%.2f\n",
            giorno,
            stat->num_utenti_serviti_day,
            stat->num_utenti_non_serviti_day,
            stat->num_piatti_day,
            stat->num_primi_piatti_day,
            stat->num_secondi_piatti_day,
            stat->num_dolci_day,
            avg_day,
            avg_primi,
            avg_secondi,
            avg_dolci,
            avg_cassa,
            stat->num_piatti_avanzati_day,
            stat->num_primi_piatti_avanzati_day,
            stat->num_secondi_piatti_avanzati_day,
            stat->num_dolci_avanzati_day,
            stat->num_operatori_attivi_day,
            stat->num_pause_day,
            stat->incasso_day
            );

    fclose(f);
}

void salva_statistiche_finali_csv(const char *filename, const Statistiche *stat, int giorni_totali) {
    //non ho bisogno di una inizializzazione preventiva, faccio tutto insieme
    if (!stat || giorni_totali <= 0) return;

    FILE *f = fopen(filename, "w");
    if (f == NULL) return;

    fprintf(f,  "Giorno,UtentiServiti,UtentiNonServiti,"
                "PiattiTot,Primi,Secondi,Dolci,"
                "AttesaMediaTot,AttesaPrimi,AttesaSecondi,AttesaDolci,AttesaCassa,"
                "AvanziTot,AvanziPrimi,AvanziSecondi,AvanziDolci,"
                "OperatoriAttivi,Pause,"
                "Incasso\n");

    double avg_tot = (stat->num_utenti_serviti_tot > 0) ? (stat->tempo_attesa_totale / stat->num_utenti_serviti_tot) : 0.0;
    double avg_primi = (stat->num_servizi_primi_tot > 0) ? (stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot) : 0.0;
    double avg_secondi = (stat->num_servizi_secondi_tot > 0) ? (stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot) : 0.0;
    double avg_dolci = (stat->num_servizi_dolci_tot > 0) ? (stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot) : 0.0;
    double avg_cassa = (stat->num_servizi_cassa_tot > 0) ? (stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot) : 0.0;

    // Scrittura riga unica finale
    fprintf(f, "%d,%d,%d,%.2f,%.2f,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f\n",
            giorni_totali,
            stat->num_utenti_serviti_tot,
            stat->num_utenti_non_serviti_tot,
            (double)stat->num_utenti_serviti_tot / giorni_totali,     // media utenti giornalieri
            (double)stat->num_utenti_non_serviti_tot / giorni_totali, // media persi giornalieri
            avg_tot,
            avg_primi,
            avg_secondi,
            avg_dolci,
            avg_cassa,
            stat->num_piatti_tot,
            stat->num_primi_piatti_tot,
            stat->num_secondi_piatti_tot,
            stat->num_dolci_tot,
            stat->num_piatti_avanzati_tot,
            stat->num_primi_piatti_avanzati_tot,
            stat->num_secondi_piatti_avanzati_tot,
            stat->num_dolci_avanzati_tot,
            stat->num_operatori_attivi_tot,
            stat->num_pause_tot,
            (double)stat->num_pause_tot / giorni_totali, // media pause giornaliere
            stat->incasso_tot,
            stat->incasso_tot / giorni_totali // incasso medio
            );

    fclose(f);
}

int string_to_int(const char *s, int *i) {
    char *endptr;

    *i = (int)strtol(s, &endptr, 10);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
}

int string_to_real(const char *s, double *d) {
    char *endptr;

    *d = strtod(s, &endptr);

    // Controllo che il valore del parametro sia valido (non: xyz, xyz123, 123xyz)
    if(endptr == s || (*endptr != '\0' && *endptr != '\n')) {
        return 0;
    }

    return 1;
}

int genera_valore_intervallo(int val, int percent) {
    int valp = val + val * percent / 100.f;
    int valn = val - val * percent / 100.f;

    // 0 <> 32.000 % (valp + 1 - valn) = 0 <> (valp - valn) + valn = valn <> valp
    return (rand() % (valp + 1 - valn)) + valn;
}

void sleep_ns(time_t ns) {
    struct timespec delay = {
        .tv_sec  = ns / 1e9,
        .tv_nsec = ns % (long)1e9
    };

    nanosleep(&delay, NULL);
}

void handle_signal(int sig, void (*handler)(int)) {
    struct sigaction sa;

    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(sig, &sa, NULL);
}
