#define _GNU_SOURCE

#include <utility.h>

#include <stdarg.h>

#include <ipc/semaphores.h>

static int reserve_stdout(int id, int i) {
    semerr_t err;

    do {
        err = sem_lock(id, i);
    } while(err == SEM_INT_ERR);

    return err == SEM_SUCCESS;
}

void LOG_RSP(int id_sem, const char *fmt, ...) {
    va_list args;

    if(id_sem != -1) {
        if(!reserve_stdout(id_sem, 0)) {
            return;
        }
    }

    printf(LOG_COLOR_YELLOW "[%6d] RESPONSABILE MENSA: ", getpid());

    va_start(args, fmt);
    vprintf(fmt, args);
    fflush(stdout);
    va_end(args);

    printf(LOG_COLOR_END "\n");

    if(id_sem != -1) {
        sem_release(id_sem, 0);
    }
}

void LOG_OPR(int id_sem, const char *fmt, ...) {
    va_list args;

    if(!reserve_stdout(id_sem, 0)) {
        return;
    }

    printf(LOG_COLOR_GREEN "[%6d] OPERATORE: ", getpid());

    va_start(args, fmt);
    vprintf(fmt, args);
    fflush(stdout);
    va_end(args);

    printf(LOG_COLOR_END "\n");

    sem_release(id_sem, 0);
}

void LOG_USR(int id_sem, const char *fmt, ...) {
    va_list args;

    if(!reserve_stdout(id_sem, 0)) {
        return;
    }

    printf(LOG_COLOR_CYAN "[%6d] UTENTE: ", getpid());

    va_start(args, fmt);
    vprintf(fmt, args);
    fflush(stdout);
    va_end(args);

    printf(LOG_COLOR_END "\n");

    sem_release(id_sem, 0);
}

void LOG_TER(int id_sem, const char *fmt, ...) {
    va_list args;

    if(!reserve_stdout(id_sem, 0)) {
        return;
    }

    printf(LOG_COLOR_WHITE "[%6d] TERMINALE: ", getpid());

    va_start(args, fmt);
    vprintf(fmt, args);
    fflush(stdout);
    va_end(args);

    printf(LOG_COLOR_END "\n");

    sem_release(id_sem, 0);
}

void LOG_COMM_DIS(int id_sem, const char *fmt, ...) {
    va_list args;

    if(!reserve_stdout(id_sem, 0)) {
        return;
    }

    printf(LOG_COLOR_PURPLE "[%6d] COMMUNICATION DISORDER: ", getpid());

    va_start(args, fmt);
    vprintf(fmt, args);
    fflush(stdout);
    va_end(args);

    printf(LOG_COLOR_END "\n");

    sem_release(id_sem, 0);
}

void LOG_NEW_USRS(int id_sem, const char *fmt, ...) {
    va_list args;

    if(!reserve_stdout(id_sem, 0)) {
        return;
    }

    printf(LOG_COLOR_BLUE "[%6d] ADD NEW USERS: ", getpid());

    va_start(args, fmt);
    vprintf(fmt, args);
    fflush(stdout);
    va_end(args);

    printf(LOG_COLOR_END "\n");

    sem_release(id_sem, 0);
}

void set_clock_time(SimClock *clock, int hh, int mm) {
    if(!clock) {
        return;
    }

    if(hh < 0 || hh > 23) {
        return;
    }

    if(mm < 0 || mm > 59) {
        return;
    }

    uint64_t total_minutes = (uint64_t)hh * 60ULL + (uint64_t)mm;

    clock->clock = total_minutes * clock->n_nano_secs;
}

// Confronta il clock corrente con un orario specifico (hh:mm)
// Ritorna: -1 se clock < hh:mm, 0 se uguale, 1 se clock > hh:mm
int compare_clock_time(const SimClock *clock, int hh, int mm) {
    if(!clock) {
        return -99;
    }

    // Converti hh:mm in nanosecondi dalla mezzanotte
    uint64_t target_time = ((uint64_t)hh * 60ULL + (uint64_t)mm) * clock->n_nano_secs;

    if(clock->clock > target_time) {
        return 1;
    } else if(clock->clock < target_time) {
        return -1;
    }

    return 0;
}

// Verifica se il clock e' in un range temporale e se e' multiplo di mm minuti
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

    if(mm == 0) {
        return 1;
    }

    // Verifica se siamo su un multiplo di mm minuti
    uint64_t minutes_from_midnight = clock->clock / clock->n_nano_secs;
    return (minutes_from_midnight % (uint64_t)mm) == 0;
}

// Avanza il clock di un minuto simulato, gestendo il cambio giorno
void step_clock_time(SimClock *clock) {
    if(!clock) {
        return;
    }

    // Dormi per il tempo necessario
    sleep_ns(clock->n_nano_secs);

    // Incrementa il clock di un minuto
    clock->clock += clock->n_nano_secs;

    // Gestisci il cambio giorno (24 ore = 1440 minuti)
    uint64_t nanoseconds_per_day = 24ULL * 60ULL * clock->n_nano_secs;
    if(clock->clock >= nanoseconds_per_day) {
        clock->clock = clock->clock % nanoseconds_per_day;
        clock->day++;
    }
}

int get_clock_minutes(const SimClock *clock) {
    if(!clock) {
        return -1;
    }

    return (clock->clock / clock->n_nano_secs) % 60ULL;
}

int get_clock_hours(const SimClock *clock) {
    if(!clock) {
        return -1;
    }

    return (clock->clock / (clock->n_nano_secs * 60ULL)) % 24ULL;
}

void stampa_statistiche_giornaliere(FILE *stream, Statistiche *stat, int day) {
    if(!stat) {
        return;
    }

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

    fprintf(stream, LOG_COLOR_YELLOW "\n========== STATISTICHE GIORNALIERE - GIORNO %3d ==========\n\n" LOG_COLOR_END, day);

    fprintf(stream, LOG_COLOR_YELLOW "-------------------- SEZIONE OPERATORI -------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di OPERATORI attivi:             %10d          \n"   LOG_COLOR_END, stat->num_operatori_attivi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PAUSE effettuate:             %10d          \n\n" LOG_COLOR_END, stat->num_pause_day);

    fprintf(stream, LOG_COLOR_YELLOW "--------------------- SEZIONE UTENTI ---------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  GENERALI:                                               \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI serviti:               %10d          \n"   LOG_COLOR_END, stat->num_utenti_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI non serviti:           %10d          \n"   LOG_COLOR_END, stat->num_utenti_non_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI digiunanti:            %10d          \n"   LOG_COLOR_END, stat->num_utenti_rinuncia_day);
    fprintf(stream, LOG_COLOR_YELLOW "  TEMPI DI ATTESA:                                        \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa complessivo:      %10.1lf m     \n"   LOG_COLOR_END, media_compl_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TIMBRATRICE:      %10.1lf m     \n"   LOG_COLOR_END, media_timbr_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione PRIMI:   %10.1lf m     \n"   LOG_COLOR_END, media_primi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione SECONDI: %10.1lf m     \n"   LOG_COLOR_END, media_secondi_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CAFFE':  %10.1lf m     \n"   LOG_COLOR_END, media_caffe_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CASSA:   %10.1lf m     \n"   LOG_COLOR_END, media_cassa_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TAVOLI:           %10.1lf m     \n\n" LOG_COLOR_END, media_tavoli_day);

    fprintf(stream, LOG_COLOR_YELLOW "--------------------- SEZIONE PIATTI ---------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  PIATTI DISTRIBUITI:                                     \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti distribuiti:           %10d          \n"   LOG_COLOR_END, stat->num_piatti_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI distribuiti:            %10d          \n"   LOG_COLOR_END, stat->num_primi_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI distribuiti:          %10d          \n"   LOG_COLOR_END, stat->num_secondi_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' distribuiti:           %10d          \n"   LOG_COLOR_END, stat->num_caffe_serviti_day);
    fprintf(stream, LOG_COLOR_YELLOW "  PIATTI AVANZATI:                                        \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti avanzati:              %10d          \n"   LOG_COLOR_END, stat->num_piatti_avanzati_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI avanzati:               %10d          \n"   LOG_COLOR_END, stat->num_primi_avanzati_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI avanzati:             %10d          \n"   LOG_COLOR_END, stat->num_secondi_avanzati_day);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' avanzati:                     N/A    \n\n" LOG_COLOR_END);

    fprintf(stream, LOG_COLOR_YELLOW "---------------------- SEZIONE CASSA ---------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo giornaliero:                   $ %10.2lf       \n\n" LOG_COLOR_END, stat->ricavo_day);
}

void stampa_statistiche_totali(FILE *stream, Statistiche *stat, int days) {
    if(!stat) {
        return;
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

    fprintf(stream, LOG_COLOR_YELLOW "\n============= STATISTICHE TOTALI SIMULAZIONE =============\n\n" LOG_COLOR_END);

    fprintf(stream, LOG_COLOR_YELLOW "-------------------- SEZIONE OPERATORI -------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di OPERATORI attivi:             %10d          \n"   LOG_COLOR_END, stat->num_operatori_attivi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PAUSE effettuate:             %10d          \n\n" LOG_COLOR_END, stat->num_pause_tot);

    fprintf(stream, LOG_COLOR_YELLOW "--------------------- SEZIONE UTENTI ---------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  GENERALI:                                               \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI serviti:               %10d          \n"   LOG_COLOR_END, stat->num_utenti_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI non serviti:           %10d          \n"   LOG_COLOR_END, stat->num_utenti_non_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di UTENTI digiunanti:            %10d          \n"   LOG_COLOR_END, stat->num_utenti_rinuncia_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  TEMPI DI ATTESA:                                        \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa complessivo:      %10.1lf m     \n"   LOG_COLOR_END, media_compl_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TIMBRATRICE:      %10.1lf m     \n"   LOG_COLOR_END, media_timbr_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione PRIMI:   %10.1lf m     \n"   LOG_COLOR_END, media_primi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione SECONDI: %10.1lf m     \n"   LOG_COLOR_END, media_secondi_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CAFFE':  %10.1lf m     \n"   LOG_COLOR_END, media_caffe_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa stazione CASSA:   %10.1lf m     \n"   LOG_COLOR_END, media_cassa_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Tempo medio di attesa TAVOLI:           %10.1lf m     \n\n" LOG_COLOR_END, media_tavoli_tot);

    fprintf(stream, LOG_COLOR_YELLOW "--------------------- SEZIONE PIATTI ---------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  PIATTI DISTRIBUITI:                                     \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti distribuiti:           %10d          \n"   LOG_COLOR_END, stat->num_piatti_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI distribuiti:            %10d          \n"   LOG_COLOR_END, stat->num_primi_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI distribuiti:          %10d          \n"   LOG_COLOR_END, stat->num_secondi_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' distribuiti:           %10d          \n"   LOG_COLOR_END, stat->num_caffe_serviti_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  PIATTI AVANZATI:                                        \n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di piatti avanzati:              %10d          \n"   LOG_COLOR_END, stat->num_piatti_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di PRIMI avanzati:               %10d          \n"   LOG_COLOR_END, stat->num_primi_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di SECONDI avanzati:             %10d          \n"   LOG_COLOR_END, stat->num_secondi_avanzati_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Numero di CAFFE' avanzati:                     N/A    \n\n" LOG_COLOR_END);

    fprintf(stream, LOG_COLOR_YELLOW "---------------------- SEZIONE CASSA ---------------------\n"   LOG_COLOR_END);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo totale:                        $ %10.2lf       \n"   LOG_COLOR_END, stat->ricavo_tot);
    fprintf(stream, LOG_COLOR_YELLOW "  - Ricavo medio giornaliero:             $ %10.2lf       \n\n" LOG_COLOR_END, stat->ricavo_tot / days);
}

void aggiorna_statistiche_totali(Statistiche *stat) {
    /* ===== OPERATORI ===== */
    stat->num_operatori_attivi_tot += stat->num_operatori_attivi_day;
    stat->num_operatori_attivi_day = 0;

    stat->num_pause_tot += stat->num_pause_day;
    stat->num_pause_day = 0;

    /* ===== UTENTI ===== */
    stat->num_utenti_serviti_tot += stat->num_utenti_serviti_day;
    stat->num_utenti_serviti_day = 0;

    stat->num_utenti_non_serviti_tot += stat->num_utenti_non_serviti_day;
    stat->num_utenti_non_serviti_day = 0;

    stat->num_utenti_rinuncia_tot += stat->num_utenti_rinuncia_day;
    stat->num_utenti_rinuncia_day = 0;

    /* ===== PIATTI SERVITI ===== */
    stat->num_piatti_serviti_tot += stat->num_piatti_serviti_day;
    stat->num_piatti_serviti_day = 0;

    stat->num_primi_serviti_tot += stat->num_primi_serviti_day;
    stat->num_primi_serviti_day = 0;

    stat->num_secondi_serviti_tot += stat->num_secondi_serviti_day;
    stat->num_secondi_serviti_day = 0;

    stat->num_caffe_serviti_tot += stat->num_caffe_serviti_day;
    stat->num_caffe_serviti_day = 0;

    /* ===== PIATTI AVANZATI ===== */
    stat->num_piatti_avanzati_tot += stat->num_piatti_avanzati_day;
    stat->num_piatti_avanzati_day = 0;

    stat->num_primi_avanzati_tot += stat->num_primi_avanzati_day;
    stat->num_primi_avanzati_day = 0;

    stat->num_secondi_avanzati_tot += stat->num_secondi_avanzati_day;
    stat->num_secondi_avanzati_day = 0;

    stat->num_caffe_avanzati_day = 0;

    /* ===== TEMPI DI ATTESA ===== */
    // Reset delle somme giornaliere
    stat->tempo_medio_complessivo_day = 0.0;
    stat->tempo_medio_timbratrice_day = 0.0;
    stat->tempo_medio_primi_day = 0.0;
    stat->tempo_medio_secondi_day = 0.0;
    stat->tempo_medio_caffe_day = 0.0;
    stat->tempo_medio_cassa_day = 0.0;
    stat->tempo_medio_tavoli_day = 0.0;

    // Reset dei campioni giornalieri
    stat->campioni_compl_day = 0;
    stat->campioni_timbr_day = 0;
    stat->campioni_primi_day = 0;
    stat->campioni_secondi_day = 0;
    stat->campioni_caffe_day = 0;
    stat->campioni_cassa_day = 0;
    stat->campioni_tavoli_day = 0;

    /* ===== RICAVI ===== */
    stat->ricavo_tot += stat->ricavo_day;
    stat->ricavo_day = 0.0;
}

// /*void inizializzazione_statistiche(Statistiche *stat){
//     if(!stat) {
//         return;
//     }

//     stat->num_utenti_serviti_tot = 0;
//     stat->num_utenti_non_serviti_tot = 0;
//     stat->num_utenti_serviti_day = 0;
//     stat->num_utenti_non_serviti_day = 0;
//     stat->num_utenti_serviti_avg_day = 0;
//     stat->num_utenti_non_serviti_avg_day = 0;

//     stat->num_piatti_tot = 0;
//     stat->num_primi_piatti_tot = 0;
//     stat->num_secondi_piatti_tot = 0;
//     stat->num_dolci_tot = 0;

//     stat->num_piatti_day = 0;
//     stat->num_primi_piatti_day = 0;
//     stat->num_secondi_piatti_day = 0;
//     stat->num_dolci_day = 0;

//     stat->num_piatti_avg_day = 0;
//     stat->num_primi_piatti_avg_day = 0;
//     stat->num_secondi_piatti_avg_day = 0;
//     stat->num_dolci_avg_day = 0;

//     stat->num_piatti_avanzati_tot = 0;
//     stat->num_primi_piatti_avanzati_tot = 0;
//     stat->num_secondi_piatti_avanzati_tot = 0;
//     stat->num_dolci_avanzati_tot = 0;

//     stat->num_piatti_avanzati_day = 0;
//     stat->num_primi_piatti_avanzati_day = 0;
//     stat->num_secondi_piatti_avanzati_day = 0;
//     stat->num_dolci_avanzati_day = 0;

//     stat->num_piatti_avanzati_avg_day = 0;
//     stat->num_primi_piatti_avanzati_avg_day = 0;
//     stat->num_secondi_piatti_avanzati_avg_day = 0;
//     stat->num_dolci_avanzati_avg_day = 0;

//     stat->tempo_attesa_totale = 0.0;
//     stat->tempo_attesa_primi_totale = 0.0;
//     stat->tempo_attesa_secondi_totale = 0.0;
//     stat->tempo_attesa_dolci_totale = 0.0;
//     stat->tempo_attesa_cassa_totale = 0.0;
    
//     stat->tempo_attesa_day = 0.0;
//     stat->tempo_attesa_primi_day = 0.0;
//     stat->tempo_attesa_secondi_day = 0.0;
//     stat->tempo_attesa_dolci_day = 0.0;
//     stat->tempo_attesa_cassa_day = 0.0;

//     stat->num_servizi_primi_tot = 0;
//     stat->num_servizi_secondi_tot = 0;
//     stat->num_servizi_dolci_tot = 0;
//     stat->num_servizi_cassa_tot = 0;
    
//     stat->num_servizi_primi_day = 0;
//     stat->num_servizi_secondi_day = 0;
//     stat->num_servizi_dolci_day = 0;
//     stat->num_servizi_cassa_day = 0;

//     stat->tempo_attesa_medio_tot = 0.0;
//     stat->tempo_attesa_medio_primi_tot = 0.0;
//     stat->tempo_attesa_medio_secondi_tot = 0.0;
//     stat->tempo_attesa_medio_dolci_tot = 0.0;
//     stat->tempo_attesa_medio_avg_day = 0.0;
//     stat->tempo_attesa_medio_primi_avg_day = 0.0;
//     stat->tempo_attesa_medio_secondi_avg_day = 0.0;
//     stat->tempo_attesa_medio_dolci_avg_day = 0.0;

//     stat->num_operatori_attivi_day = 0;
//     stat->num_operatori_attivi_tot = 0;
//     stat->num_pause_day = 0;
//     stat->num_pause_tot = 0;

//     stat->incasso_day = 0.0;
//     stat->incasso_tot = 0.0;
//     stat->incasso_day_avg = 0.0;
// }

// void aggiorna_statistiche_fine_giornata(Statistiche *stat, int giorno_corrente) {
//     if(!stat && giorno_corrente > 0) {
//         return;
//     }
//     // Serve fare qualcosa qui?
// }

// void azzeramento_statistiche_giornaliere(Statistiche *stat){
//     if(!stat) {
//         return;
//     }

//     stat->num_utenti_serviti_day = 0;
//     stat->num_utenti_non_serviti_day = 0;

//     stat->num_piatti_day = 0;
//     stat->num_primi_piatti_day = 0;
//     stat->num_secondi_piatti_day = 0;
//     stat->num_dolci_day = 0;

//     stat->num_piatti_avanzati_day = 0;
//     stat->num_primi_piatti_avanzati_day = 0;
//     stat->num_secondi_piatti_avanzati_day = 0;
//     stat->num_dolci_avanzati_day = 0;
    
//     stat->tempo_attesa_day = 0.0;
//     stat->tempo_attesa_primi_day = 0.0;
//     stat->tempo_attesa_secondi_day = 0.0;
//     stat->tempo_attesa_dolci_day = 0.0;
//     stat->tempo_attesa_cassa_day = 0.0;
    
//     stat->num_servizi_primi_day = 0;
//     stat->num_servizi_secondi_day = 0;
//     stat->num_servizi_dolci_day = 0;
//     stat->num_servizi_cassa_day = 0;

//     stat->num_operatori_attivi_day = 0;
//     stat->num_pause_day = 0;

//     stat->incasso_day = 0.0;
// }

// void stampa_statistiche_giornaliere(const Statistiche *stat, int giorno){
//     if(!stat || giorno <= 0) {
//         return;
//     }
//     /*

//     printf("\n");
//     printf("========================================\n");
//     printf("    STATISTICHE GIORNO %d\n", giorno);
//     printf("========================================\n\n");

//     printf("--- UTENTI ---\n");
//     printf("  Utenti serviti:      %d\n", stat->num_utenti_serviti_day);
//     printf("  Utenti non serviti:  %d\n", stat->num_utenti_non_serviti_day);
//     printf("\n");

//     printf("--- PIATTI DISTRIBUITI ---\n");
//     printf("  Totali:              %d\n", stat->num_piatti_day);
//     printf("  Primi:               %d\n", stat->num_primi_piatti_day);
//     printf("  Secondi:             %d\n", stat->num_secondi_piatti_day);
//     printf("  Dolci/Caffe':        %d\n", stat->num_dolci_day);
//     printf("\n");

//     printf("--- TEMPI DI ATTESA MEDI (OGGI) ---\n");
//     double avg_day = (stat->num_utenti_serviti_day > 0) ? (stat->tempo_attesa_day / stat->num_utenti_serviti_day) : 0.0;
//     double avg_primi = (stat->num_servizi_primi_day > 0) ? (stat->tempo_attesa_primi_day / stat->num_servizi_primi_day) : 0.0;
//     double avg_secondi = (stat->num_servizi_secondi_day > 0) ? (stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day) : 0.0;
//     double avg_dolci = (stat->num_servizi_dolci_day > 0) ? (stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day) : 0.0;
//     double avg_cassa = (stat->num_servizi_cassa_day > 0) ? (stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day) : 0.0;

//     printf("  Complessivo:         %.6f s\n", avg_day);
//     printf("  Primi:               %.6f s\n", avg_primi);
//     printf("  Secondi:             %.6f s\n", avg_secondi);
//     printf("  Dolci:               %.6f s\n", avg_dolci);
//     printf("  Cassa:               %.6f s\n", avg_cassa);
//     printf("\n");

//     printf("--- PIATTI AVANZATI ---\n");
//     printf("  Totali:              %d\n", stat->num_piatti_avanzati_day);
//     printf("  Primi:               %d\n", stat->num_primi_piatti_avanzati_day);
//     printf("  Secondi:             %d\n", stat->num_secondi_piatti_avanzati_day);
//     printf("  Dolci:               %d\n", stat->num_dolci_avanzati_day);
//     printf("\n");

//     printf("--- OPERATORI ---\n");
//     printf("  Operatori attivi:    %d\n", stat->num_operatori_attivi_day);
//     printf("  Pause effettuate:    %d\n", stat->num_pause_day);
//     printf("\n");

//     printf("--- INCASSO ---\n");
//     printf("  Incasso giornaliero: %.2f EUR\n", stat->incasso_day);
//     printf("\n");*/
// }

// void stampa_statistiche_finali(const Statistiche *stat, int giorni_totali){
//     if(!stat || giorni_totali <= 0) {
//         return;
//     }
//     /*
//     printf("\n");
//     printf("========================================\n");
//     printf("    STATISTICHE FINALI SIMULAZIONE\n");
//     printf("========================================\n\n");

//     printf("--- UTENTI (TOTALI) ---\n");
//     printf("  Utenti serviti:                 %d\n", stat->num_utenti_serviti_tot);
//     printf("  Utenti non serviti:             %d\n", stat->num_utenti_non_serviti_tot);
//     printf("\n");

//     printf("--- UTENTI (MEDIA GIORNALIERA) ---\n");
//     printf("  Utenti serviti:                 %.2f\n", (double)stat->num_utenti_serviti_tot / giorni_totali);
//     printf("  Utenti non serviti:             %.2f\n", (double)stat->num_utenti_non_serviti_tot / giorni_totali);
//     printf("\n");

//     printf("--- TEMPI DI ATTESA MEDI (TUTTA LA SIMULAZIONE) ---\n");
//     double avg_tot = (stat->num_utenti_serviti_tot > 0) ? (stat->tempo_attesa_totale / stat->num_utenti_serviti_tot) : 0.0;
//     double avg_primi = (stat->num_servizi_primi_tot > 0) ? (stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot) : 0.0;
//     double avg_secondi = (stat->num_servizi_secondi_tot > 0) ? (stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot) : 0.0;
//     double avg_dolci = (stat->num_servizi_dolci_tot > 0) ? (stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot) : 0.0;
//     double avg_cassa = (stat->num_servizi_cassa_tot > 0) ? (stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot) : 0.0;

//     printf("  Complessivo:                    %.6f s\n", avg_tot);
//     printf("  Stazione PRIMI:                 %.6f s\n", avg_primi);
//     printf("  Stazione SECONDI:               %.6f s\n", avg_secondi);
//     printf("  Stazione DESSERT:               %.6f s\n", avg_dolci);
//     printf("  Stazione CASSA:                 %.6f s\n", avg_cassa);
//     printf("\n");

//     printf("--- PIATTI DISTRIBUITI (TOTALI) ---\n");
//     printf("  Totali:                         %d\n", stat->num_piatti_tot);
//     printf("  Primi:                          %d\n", stat->num_primi_piatti_tot);
//     printf("  Secondi:                        %d\n", stat->num_secondi_piatti_tot);
//     printf("  Dolci/Caffe':                   %d\n", stat->num_dolci_tot);
//     printf("\n");

//     printf("--- PIATTI AVANZATI (TOTALI) ---\n");
//     printf("  Totali:                         %d\n", stat->num_piatti_avanzati_tot);
//     printf("  Primi:                          %d\n", stat->num_primi_piatti_avanzati_tot);
//     printf("  Secondi:                        %d\n", stat->num_secondi_piatti_avanzati_tot);
//     printf("  Dolci:                          %d\n", stat->num_dolci_avanzati_tot);
//     printf("\n");

//     printf("--- OPERATORI ---\n");
//     printf("  Operatori attivi (totali):      %d\n", stat->num_operatori_attivi_tot);
//     printf("  Pause totali:                   %d\n", stat->num_pause_tot);
//     printf("  Pause medie giornaliere:        %.2f\n", (double)stat->num_pause_tot / giorni_totali);
//     printf("\n");

//     printf("--- INCASSO ---\n");
//     printf("  Incasso totale:                 %.2f EUR\n", stat->incasso_tot);
//     printf("  Incasso medio giornaliero:      %.2f EUR\n", stat->incasso_tot / giorni_totali);
//     printf("\n");*/
// }

// void inizializza_file_output(const char *filename) {
//     FILE *f = fopen(filename, "w"); // cancella il contenuto precedente
//     if (f == NULL) {
//         perror("Errore creazione file output");
//         return;
//     }
//     fprintf(f, "--- LOG SIMULAZIONE MENSA ---\n");
//     fclose(f);
// }

// void salva_statistiche_giornaliere_txt(const char *filename, const Statistiche *stat, int giorno) {
//     if (!stat) return;

//     FILE *f = fopen(filename, "a"); // scrive in coda
//     if (f == NULL) return;

//     fprintf(f, "\n");
//     fprintf(f, "========================================\n");
//     fprintf(f, "    STATISTICHE GIORNO %d\n", giorno);
//     fprintf(f, "========================================\n\n");

//     fprintf(f, "--- UTENTI ---\n");
//     fprintf(f, "  Utenti serviti:      %d\n", stat->num_utenti_serviti_day);
//     fprintf(f, "  Utenti non serviti:  %d\n", stat->num_utenti_non_serviti_day);
//     fprintf(f, "\n");

//     fprintf(f, "--- PIATTI DISTRIBUITI ---\n");
//     fprintf(f, "  Totali:              %d\n", stat->num_piatti_day);
//     fprintf(f, "  Primi:               %d\n", stat->num_primi_piatti_day);
//     fprintf(f, "  Secondi:             %d\n", stat->num_secondi_piatti_day);
//     fprintf(f, "  Dolci/Caffe':        %d\n", stat->num_dolci_day);
//     fprintf(f, "\n");

//     fprintf(f, "--- TEMPI DI ATTESA MEDI (OGGI) ---\n");
//     double avg_day = (stat->num_utenti_serviti_day > 0) ? (stat->tempo_attesa_day / stat->num_utenti_serviti_day) : 0.0;
//     double avg_primi = (stat->num_servizi_primi_day > 0) ? (stat->tempo_attesa_primi_day / stat->num_servizi_primi_day) : 0.0;
//     double avg_secondi = (stat->num_servizi_secondi_day > 0) ? (stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day) : 0.0;
//     double avg_dolci = (stat->num_servizi_dolci_day > 0) ? (stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day) : 0.0;
//     double avg_cassa = (stat->num_servizi_cassa_day > 0) ? (stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day) : 0.0;

//     fprintf(f, "  Complessivo:         %.6f s\n", avg_day);
//     fprintf(f, "  Primi:               %.6f s\n", avg_primi);
//     fprintf(f, "  Secondi:             %.6f s\n", avg_secondi);
//     fprintf(f, "  Dolci:               %.6f s\n", avg_dolci);
//     fprintf(f, "  Cassa:               %.6f s\n", avg_cassa);
//     fprintf(f, "\n");

//     fprintf(f, "--- PIATTI AVANZATI ---\n");
//     fprintf(f, "  Totali:              %d\n", stat->num_piatti_avanzati_day);
//     fprintf(f, "  Primi:               %d\n", stat->num_primi_piatti_avanzati_day);
//     fprintf(f, "  Secondi:             %d\n", stat->num_secondi_piatti_avanzati_day);
//     fprintf(f, "  Dolci:               %d\n", stat->num_dolci_avanzati_day);
//     fprintf(f, "\n");

//     fprintf(f, "--- OPERATORI ---\n");
//     fprintf(f, "  Operatori attivi:    %d\n", stat->num_operatori_attivi_day);
//     fprintf(f, "  Pause effettuate:    %d\n", stat->num_pause_day);
//     fprintf(f, "\n");

//     fprintf(f, "--- INCASSO ---\n");
//     fprintf(f, "  Incasso giornaliero: %.2f EUR\n", stat->incasso_day);
//     fprintf(f, "\n");

//     fclose(f);
// }

// void salva_statistiche_finali_txt(const char *filename, const Statistiche *stat, int giorni_totali) {
//     if (!stat || giorni_totali <= 0) return;

//     FILE *f = fopen(filename, "a");
//     if (f == NULL) return;

//     fprintf(f, "\n");
//     fprintf(f, "========================================\n");
//     fprintf(f, "    STATISTICHE FINALI SIMULAZIONE\n");
//     fprintf(f, "========================================\n\n");

//     fprintf(f, "--- UTENTI (TOTALI) ---\n");
//     fprintf(f, "  Utenti serviti:                 %d\n", stat->num_utenti_serviti_tot);
//     fprintf(f, "  Utenti non serviti:             %d\n", stat->num_utenti_non_serviti_tot);
//     fprintf(f, "\n");

//     fprintf(f, "--- UTENTI (MEDIA GIORNALIERA) ---\n");
//     fprintf(f, "  Utenti serviti:                 %.2f\n", (double)stat->num_utenti_serviti_tot / giorni_totali);
//     fprintf(f, "  Utenti non serviti:             %.2f\n", (double)stat->num_utenti_non_serviti_tot / giorni_totali);
//     fprintf(f, "\n");

//     fprintf(f, "--- TEMPI DI ATTESA MEDI (TUTTA LA SIMULAZIONE) ---\n");
    
//     double avg_tot = (stat->num_utenti_serviti_tot > 0) ? (stat->tempo_attesa_totale / stat->num_utenti_serviti_tot) : 0.0;
//     double avg_primi = (stat->num_servizi_primi_tot > 0) ? (stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot) : 0.0;
//     double avg_secondi = (stat->num_servizi_secondi_tot > 0) ? (stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot) : 0.0;
//     double avg_dolci = (stat->num_servizi_dolci_tot > 0) ? (stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot) : 0.0;
//     double avg_cassa = (stat->num_servizi_cassa_tot > 0) ? (stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot) : 0.0;

//     fprintf(f, "  Complessivo:                    %.6f s\n", avg_tot);
//     fprintf(f, "  Stazione PRIMI:                 %.6f s\n", avg_primi);
//     fprintf(f, "  Stazione SECONDI:               %.6f s\n", avg_secondi);
//     fprintf(f, "  Stazione DESSERT:               %.6f s\n", avg_dolci);
//     fprintf(f, "  Stazione CASSA:                 %.6f s\n", avg_cassa);
//     fprintf(f, "\n");

//     fprintf(f, "--- PIATTI DISTRIBUITI (TOTALI) ---\n");
//     fprintf(f, "  Totali:                         %d\n", stat->num_piatti_tot);
//     fprintf(f, "  Primi:                          %d\n", stat->num_primi_piatti_tot);
//     fprintf(f, "  Secondi:                        %d\n", stat->num_secondi_piatti_tot);
//     fprintf(f, "  Dolci/Caffe':                   %d\n", stat->num_dolci_tot);
//     fprintf(f, "\n");

//     fprintf(f, "--- PIATTI AVANZATI (TOTALI) ---\n");
//     fprintf(f, "  Totali:                         %d\n", stat->num_piatti_avanzati_tot);
//     fprintf(f, "  Primi:                          %d\n", stat->num_primi_piatti_avanzati_tot);
//     fprintf(f, "  Secondi:                        %d\n", stat->num_secondi_piatti_avanzati_tot);
//     fprintf(f, "  Dolci:                          %d\n", stat->num_dolci_avanzati_tot);
//     fprintf(f, "\n");

//     fprintf(f, "--- OPERATORI ---\n");
//     fprintf(f, "  Operatori attivi (totali):      %d\n", stat->num_operatori_attivi_tot);
//     fprintf(f, "  Pause totali:                   %d\n", stat->num_pause_tot);
//     fprintf(f, "  Pause medie giornaliere:        %.2f\n", (double)stat->num_pause_tot / giorni_totali);
//     fprintf(f, "\n");

//     fprintf(f, "--- INCASSO ---\n");
//     fprintf(f, "  Incasso totale:                 %.2f EUR\n", stat->incasso_tot);
//     fprintf(f, "  Incasso medio giornaliero:      %.2f EUR\n", stat->incasso_tot / giorni_totali);
//     fprintf(f, "\n");

//     fclose(f);
// }

// void inizializza_file_output_csv(const char *filename){
//     FILE *f = fopen(filename, "w"); // non c'e' bisogno del controllo per l'intestazione perche' apro in w
//     if (f == NULL) return;

//     fprintf(f, "Giorno,UtentiServiti,UtentiNonServiti,"
//                "PiattiTot,Primi,Secondi,Dolci,"
//                "AttesaMediaTot,AttesaPrimi,AttesaSecondi,AttesaDolci,AttesaCassa,"
//                "AvanziTot,AvanziPrimi,AvanziSecondi,AvanziDolci,"
//                "OperatoriAttivi,Pause,"
//                "Incasso\n");

//     fclose(f);
// }

// void salva_statistiche_giornaliere_csv(const char *filename, const Statistiche *stat, int giorno) {
//     if (!stat) return;

//     FILE *f = fopen(filename, "a");
//     if (f == NULL) return;
    

//     double avg_day = (stat->num_utenti_serviti_day > 0) ? (stat->tempo_attesa_day / stat->num_utenti_serviti_day) : 0.0;
//     double avg_primi = (stat->num_servizi_primi_day > 0) ? (stat->tempo_attesa_primi_day / stat->num_servizi_primi_day) : 0.0;
//     double avg_secondi = (stat->num_servizi_secondi_day > 0) ? (stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day) : 0.0;
//     double avg_dolci = (stat->num_servizi_dolci_day > 0) ? (stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day) : 0.0;
//     double avg_cassa = (stat->num_servizi_cassa_day > 0) ? (stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day) : 0.0;

//     // Scrittura dei dati in una singola riga
//     fprintf(f, "%d,%d,%d,%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%.2f\n",
//             giorno,
//             stat->num_utenti_serviti_day,
//             stat->num_utenti_non_serviti_day,
//             stat->num_piatti_day,
//             stat->num_primi_piatti_day,
//             stat->num_secondi_piatti_day,
//             stat->num_dolci_day,
//             avg_day,
//             avg_primi,
//             avg_secondi,
//             avg_dolci,
//             avg_cassa,
//             stat->num_piatti_avanzati_day,
//             stat->num_primi_piatti_avanzati_day,
//             stat->num_secondi_piatti_avanzati_day,
//             stat->num_dolci_avanzati_day,
//             stat->num_operatori_attivi_day,
//             stat->num_pause_day,
//             stat->incasso_day
//             );

//     fclose(f);
// }

// void salva_statistiche_finali_csv(const char *filename, const Statistiche *stat, int giorni_totali) {
//     //non ho bisogno di una inizializzazione preventiva, faccio tutto insieme
//     if (!stat || giorni_totali <= 0) return;

//     FILE *f = fopen(filename, "w");
//     if (f == NULL) return;

//     fprintf(f,  "Giorno,UtentiServiti,UtentiNonServiti,"
//                 "PiattiTot,Primi,Secondi,Dolci,"
//                 "AttesaMediaTot,AttesaPrimi,AttesaSecondi,AttesaDolci,AttesaCassa,"
//                 "AvanziTot,AvanziPrimi,AvanziSecondi,AvanziDolci,"
//                 "OperatoriAttivi,Pause,"
//                 "Incasso\n");

//     double avg_tot = (stat->num_utenti_serviti_tot > 0) ? (stat->tempo_attesa_totale / stat->num_utenti_serviti_tot) : 0.0;
//     double avg_primi = (stat->num_servizi_primi_tot > 0) ? (stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot) : 0.0;
//     double avg_secondi = (stat->num_servizi_secondi_tot > 0) ? (stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot) : 0.0;
//     double avg_dolci = (stat->num_servizi_dolci_tot > 0) ? (stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot) : 0.0;
//     double avg_cassa = (stat->num_servizi_cassa_tot > 0) ? (stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot) : 0.0;

//     // Scrittura riga unica finale
//     fprintf(f, "%d,%d,%d,%.2f,%.2f,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f\n",
//             giorni_totali,
//             stat->num_utenti_serviti_tot,
//             stat->num_utenti_non_serviti_tot,
//             (double)stat->num_utenti_serviti_tot / giorni_totali,     // media utenti giornalieri
//             (double)stat->num_utenti_non_serviti_tot / giorni_totali, // media persi giornalieri
//             avg_tot,
//             avg_primi,
//             avg_secondi,
//             avg_dolci,
//             avg_cassa,
//             stat->num_piatti_tot,
//             stat->num_primi_piatti_tot,
//             stat->num_secondi_piatti_tot,
//             stat->num_dolci_tot,
//             stat->num_piatti_avanzati_tot,
//             stat->num_primi_piatti_avanzati_tot,
//             stat->num_secondi_piatti_avanzati_tot,
//             stat->num_dolci_avanzati_tot,
//             stat->num_operatori_attivi_tot,
//             stat->num_pause_tot,
//             (double)stat->num_pause_tot / giorni_totali, // media pause giornaliere
//             stat->incasso_tot,
//             stat->incasso_tot / giorni_totali // incasso medio
//             );

//     fclose(f);
// }*/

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

void sleep_ns(uint64_t ns) {
    struct timespec delay;

    delay.tv_sec  = (time_t)(ns / 1000000000ULL);
    delay.tv_nsec = (long)(ns % 1000000000ULL);

    nanosleep(&delay, NULL);
}

uint64_t time_ns(void) {
    struct timespec ts;

    clock_gettime(CLOCK_REALTIME, &ts);

    return (uint64_t)ts.tv_sec * 1000000000ULL + ts.tv_nsec;
}

void handle_signal(int sig, void (*handler)(int)) {
    struct sigaction sa;

    sa.sa_handler = handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(sig, &sa, NULL);
}

void remove_crlf_from_line(char *line) {
    size_t line_len = strlen(line);

    // Rimuoviamo i caratteri di a capo (\n e \r) indipendentemente dal sistema operativo
    while(line_len > 0 && (line[line_len - 1] == '\n' || line[line_len - 1] == '\r')) {
        line[line_len - 1] = '\0';
        line_len--;
    }
}

int crea_sub_processo(const char *process, char *const *argv, pid_t *pgid) {
    pid_t pid = fork();
    switch(pid) {
        case -1:
            return 0;

        case 0:
            setpgid(pid, *pgid);
            execve(process, argv, NULL);
            return 0;

        default:
            setpgid(pid, *pgid);

            if(*pgid == 0) {
                *pgid = pid;
            }
    }

    return 1;
}
