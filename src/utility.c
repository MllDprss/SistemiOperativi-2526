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

    stat->num_piatti_tot = 0;
    stat->num_primi_piatti_tot = 0;
    stat->num_secondi_piatti_tot = 0;
    stat->num_dolci_tot = 0;

    stat->num_piatti_day = 0;
    stat->num_primi_piatti_day = 0;
    stat->num_secondi_piatti_day = 0;
    stat->num_dolci_day = 0;

    stat->num_piatti_avanzati_tot = 0;
    stat->num_primi_piatti_avanzati_tot = 0;
    stat->num_secondi_piatti_avanzati_tot = 0;
    stat->num_dolci_avanzati_tot = 0;

    stat->num_piatti_avanzati_day = 0;
    stat->num_primi_piatti_avanzati_day = 0;
    stat->num_secondi_piatti_avanzati_day = 0;
    stat->num_dolci_avanzati_day = 0;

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

    stat->num_operatori_attivi_day = 0;
    stat->num_operatori_attivi_tot = 0;

    stat->num_pause_day = 0;
    stat->num_pause_tot = 0;

    stat->incasso_day = 0.0;
    stat->incasso_tot = 0.0;
}

void aggiorna_statistiche_fine_giornata(Statistiche *stat, int giorno_corrente) {
    if(!stat) {
        return;
    }
    // Fra: Serve fare qualcosa qui?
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
    if(!stat) {
        return;
    }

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

    printf("--- PIATTI AVANZATI ---\n");
    printf("  Totali:              %d\n", stat->num_piatti_avanzati_day);
    printf("  Primi:               %d\n", stat->num_primi_piatti_avanzati_day);
    printf("  Secondi:             %d\n", stat->num_secondi_piatti_avanzati_day);
    printf("  Dolci:               %d\n", stat->num_dolci_avanzati_day);
    printf("\n");

    printf("--- TEMPI DI ATTESA MEDI ---\n");
    if(stat->num_servizi_primi_day + stat->num_servizi_secondi_day + 
       stat->num_servizi_dolci_day + stat->num_servizi_cassa_day > 0) {
        int tot_servizi = stat->num_servizi_primi_day + stat->num_servizi_secondi_day + 
                          stat->num_servizi_dolci_day + stat->num_servizi_cassa_day;
        printf("  Complessivo:         %.2f secondi\n", stat->tempo_attesa_day / tot_servizi);
    } else {
        printf("  Complessivo:         N/A\n");
    }
    
    if(stat->num_servizi_primi_day > 0) {
        printf("  Stazione PRIMI:      %.2f secondi\n", stat->tempo_attesa_primi_day / stat->num_servizi_primi_day);
    } else {
        printf("  Stazione PRIMI:      N/A\n");
    }
    
    if(stat->num_servizi_secondi_day > 0) {
        printf("  Stazione SECONDI:    %.2f secondi\n", stat->tempo_attesa_secondi_day / stat->num_servizi_secondi_day);
    } else {
        printf("  Stazione SECONDI:    N/A\n");
    }
    
    if(stat->num_servizi_dolci_day > 0) {
        printf("  Stazione DESSERT:    %.2f secondi\n", stat->tempo_attesa_dolci_day / stat->num_servizi_dolci_day);
    } else {
        printf("  Stazione DESSERT:    N/A\n");
    }
    
    if(stat->num_servizi_cassa_day > 0) {
        printf("  Stazione CASSA:      %.2f secondi\n", stat->tempo_attesa_cassa_day / stat->num_servizi_cassa_day);
    } else {
        printf("  Stazione CASSA:      N/A\n");
    }
    printf("\n");

    printf("--- OPERATORI ---\n");
    printf("  Operatori attivi:    %d\n", stat->num_operatori_attivi_day);
    printf("  Pause effettuate:    %d\n", stat->num_pause_day);
    printf("\n");

    printf("--- INCASSO ---\n");
    printf("  Incasso giornaliero: %.2f EUR\n", stat->incasso_day);
    printf("\n");
}

void stampa_statistiche_finali(const Statistiche *stat, int giorni_totali){
    if(!stat || giorni_totali <= 0) {
        return;
    }

    printf("\n");
    printf("========================================\n");
    printf("    STATISTICHE FINALI SIMULAZIONE\n");
    printf("========================================\n\n");

    printf("--- UTENTI (TOTALI) ---\n");
    printf("  Utenti serviti:                 %d\n", stat->num_utenti_serviti_tot);
    printf("  Utenti non serviti:             %d\n", stat->num_utenti_non_serviti_tot);
    printf("\n");

    printf("--- UTENTI (MEDIE GIORNALIERE) ---\n");
    printf("  Utenti serviti:                 %.2f\n", (double)stat->num_utenti_serviti_tot / giorni_totali);
    printf("  Utenti non serviti:             %.2f\n", (double)stat->num_utenti_non_serviti_tot / giorni_totali);
    printf("\n");

    printf("--- PIATTI DISTRIBUITI (TOTALI) ---\n");
    printf("  Totali:                         %d\n", stat->num_piatti_tot);
    printf("  Primi:                          %d\n", stat->num_primi_piatti_tot);
    printf("  Secondi:                        %d\n", stat->num_secondi_piatti_tot);
    printf("  Dolci/Caffe':                   %d\n", stat->num_dolci_tot);
    printf("\n");

    printf("--- PIATTI DISTRIBUITI (MEDIE GIORNALIERE) ---\n");
    printf("  Totali:                         %.2f\n", (double)stat->num_piatti_tot / giorni_totali);
    printf("  Primi:                          %.2f\n", (double)stat->num_primi_piatti_tot / giorni_totali);
    printf("  Secondi:                        %.2f\n", (double)stat->num_secondi_piatti_tot / giorni_totali);
    printf("  Dolci/Caffe':                   %.2f\n", (double)stat->num_dolci_tot / giorni_totali);
    printf("\n");

    printf("--- PIATTI AVANZATI (TOTALI) ---\n");
    printf("  Totali:                         %d\n", stat->num_piatti_avanzati_tot);
    printf("  Primi:                          %d\n", stat->num_primi_piatti_avanzati_tot);
    printf("  Secondi:                        %d\n", stat->num_secondi_piatti_avanzati_tot);
    printf("  Dolci:                          %d\n", stat->num_dolci_avanzati_tot);
    printf("\n");

    printf("--- PIATTI AVANZATI (MEDIE GIORNALIERE) ---\n");
    printf("  Totali:                         %.2f\n", (double)stat->num_piatti_avanzati_tot / giorni_totali);
    printf("  Primi:                          %.2f\n", (double)stat->num_primi_piatti_avanzati_tot / giorni_totali);
    printf("  Secondi:                        %.2f\n", (double)stat->num_secondi_piatti_avanzati_tot / giorni_totali);
    printf("  Dolci:                          %.2f\n", (double)stat->num_dolci_avanzati_tot / giorni_totali);
    printf("\n");

    printf("--- TEMPI DI ATTESA MEDI (TUTTA LA SIMULAZIONE) ---\n");
    int tot_servizi_sim = stat->num_servizi_primi_tot + stat->num_servizi_secondi_tot + 
                          stat->num_servizi_dolci_tot + stat->num_servizi_cassa_tot;
    if(tot_servizi_sim > 0) {
        printf("  Complessivo:                    %.2f secondi\n", stat->tempo_attesa_totale / tot_servizi_sim);
    } else {
        printf("  Complessivo:                    N/A\n");
    }
    
    if(stat->num_servizi_primi_tot > 0) {
        printf("  Stazione PRIMI:                 %.2f secondi\n", stat->tempo_attesa_primi_totale / stat->num_servizi_primi_tot);
    } else {
        printf("  Stazione PRIMI:                 N/A\n");
    }
    
    if(stat->num_servizi_secondi_tot > 0) {
        printf("  Stazione SECONDI:               %.2f secondi\n", stat->tempo_attesa_secondi_totale / stat->num_servizi_secondi_tot);
    } else {
        printf("  Stazione SECONDI:               N/A\n");
    }
    
    if(stat->num_servizi_dolci_tot > 0) {
        printf("  Stazione DESSERT:               %.2f secondi\n", stat->tempo_attesa_dolci_totale / stat->num_servizi_dolci_tot);
    } else {
        printf("  Stazione DESSERT:               N/A\n");
    }
    
    if(stat->num_servizi_cassa_tot > 0) {
        printf("  Stazione CASSA:                 %.2f secondi\n", stat->tempo_attesa_cassa_totale / stat->num_servizi_cassa_tot);
    } else {
        printf("  Stazione CASSA:                 N/A\n");
    }
    printf("\n");

    printf("--- OPERATORI ---\n");
    printf("  Operatori attivi (totali):      %d\n", stat->num_operatori_attivi_tot);
    printf("  Pause totali:                   %d\n", stat->num_pause_tot);
    printf("  Pause medie giornaliere:        %.2f\n", (double)stat->num_pause_tot / giorni_totali);
    printf("\n");

    printf("--- INCASSO ---\n");
    printf("  Incasso totale:                 %.2f EUR\n", stat->incasso_tot);
    printf("  Incasso medio giornaliero:      %.2f EUR\n", stat->incasso_tot / giorni_totali);
    printf("\n");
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
    return rand() % (valp + 1 - valn) + valn;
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
