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
    stat->num_utenti_serviti_tot = 0;
    stat->num_utenti_non_serviti_tot = 0;
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_tot = 0;
    stat->num_primi_piatti_tot = 0;
    stat->num_secondi_piatti_tot = 0;
    stat->num_dolci_tot = 0;

    stat->num_piatti_avanzati_tot = 0;
    stat->num_primi_piatti_avanzati_tot = 0;
    stat->num_secondi_piatti_avanzati_tot = 0;
    stat->num_dolci_avanzati_tot = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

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
};

/*void aggiornamento_statistiche(struct Statistiche *stat){
    //calcolo delle statistiche avg
    //calcolo delle statistiche tot
};*/

void azzeramento_statistiche_giornaliere(Statistiche *stat){
    stat->num_utenti_serviti_avg_day = 0;
    stat->num_utenti_non_serviti_avg_day = 0;

    stat->num_piatti_avg_day = 0;
    stat->num_primi_piatti_avg_day = 0;
    stat->num_secondi_piatti_avg_day = 0;
    stat->num_dolci_avg_day = 0;

    stat->num_piatti_avanzati_avg_day = 0;
    stat->num_primi_piatti_avanzati_avg_day = 0;
    stat->num_secondi_piatti_avanzati_avg_day = 0;
    stat->num_dolci_avanzati_avg_day = 0;

    stat->tempo_attesa_medio_avg_day = 0.0;
    stat->tempo_attesa_medio_primi_avg_day = 0.0;
    stat->tempo_attesa_medio_secondi_avg_day = 0.0;
    stat->tempo_attesa_medio_dolci_avg_day = 0.0;

    stat->num_operatori_attivi_day = 0;
    
    stat->num_pause_day = 0;

    stat->incasso_day = 0.0;
};

void stampa_statistiche(Statistiche *stat, FILE *file_stat){
    fprintf(file_stat, "----- STATISTICHE TOTALI -----\n");
    fprintf(file_stat, "Numero utenti serviti totali: %d\n", stat->num_utenti_serviti_tot);
    fprintf(file_stat, "Numero utenti non serviti totali: %d\n", stat->num_utenti_non_serviti_tot);
    fprintf(file_stat, "Numero utenti serviti medi giornalieri: %d\n", stat->num_utenti_serviti_avg_day);
    fprintf(file_stat, "Numero utenti non serviti medi giornalieri: %d\n", stat->num_utenti_non_serviti_avg_day);

    fprintf(file_stat, "Numero piatti totali: %d\n", stat->num_piatti_tot);
    fprintf(file_stat, "Numero primi piatti totali: %d\n", stat->num_primi_piatti_tot);
    fprintf(file_stat, "Numero secondi piatti totali: %d\n", stat->num_secondi_piatti_tot);
    fprintf(file_stat, "Numero dolci totali: %d\n", stat->num_dolci_tot);

    fprintf(file_stat, "Numero piatti avanzati totali: %d\n", stat->num_piatti_avanzati_tot);
    fprintf(file_stat, "Numero primi piatti avanzati totali: %d\n", stat->num_primi_piatti_avanzati_tot);
    fprintf(file_stat, "Numero secondi piatti avanzati totali: %d\n", stat->num_secondi_piatti_avanzati_tot);
    fprintf(file_stat, "Numero dolci avanzati totali: %d\n", stat->num_dolci_avanzati_tot);

    fprintf(file_stat, "Numero piatti medi giornalieri: %d\n", stat->num_piatti_avg_day);
    fprintf(file_stat, "Numero primi piatti medi giornalieri: %d\n", stat->num_primi_piatti_avg_day);
    fprintf(file_stat, "Numero secondi piatti medi giornalieri: %d\n", stat->num_secondi_piatti_avg_day);
    fprintf(file_stat, "Numero dolci medi giornalieri: %d\n", stat->num_dolci_avg_day);

    fprintf(file_stat, "Numero piatti avanzati medi giornalieri: %d\n", stat->num_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero primi piatti avanzati medi giornalieri: %d\n", stat->num_primi_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero secondi piatti avanzati medi giornalieri: %d\n", stat->num_secondi_piatti_avanzati_avg_day);
    fprintf(file_stat, "Numero dolci avanzati medi giornalieri: %d\n", stat->num_dolci_avanzati_avg_day);

    fprintf(file_stat, "Tempo di attesa medio totale: %.2f\n", stat->tempo_attesa_medio_tot);
    fprintf(file_stat, "Tempo di attesa medio totale primi: %.2f\n", stat->tempo_attesa_medio_primi_tot);
    fprintf(file_stat, "Tempo di attesa medio totale secondi: %.2f\n", stat->tempo_attesa_medio_secondi_tot);
    fprintf(file_stat, "Tempo di attesa medio totale dolci: %.2f\n", stat->tempo_attesa_medio_dolci_tot);
    
    fprintf(file_stat, "Tempo di attesa medio giornaliero: %.2f\n", stat-> tempo_attesa_medio_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero primi: %.2f\n", stat-> tempo_attesa_medio_primi_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero secondi: %.2f\n", stat-> tempo_attesa_medio_secondi_avg_day);
    fprintf(file_stat, "Tempo di attesa medio giornaliero dolci: %.2f\n", stat-> tempo_attesa_medio_dolci_avg_day);

    fprintf(file_stat, "Numero operatori attivi medi giornalieri: %d\n", stat->num_operatori_attivi_day);
    fprintf(file_stat, "Numero operatori attivi totali: %d\n", stat->num_operatori_attivi_tot);

    fprintf(file_stat, "Numero pause medie giornaliere: %d\n", stat->num_pause_day);
    fprintf(file_stat, "Numero pause totali: %d\n", stat->num_pause_tot);

    fprintf(file_stat, "Incasso giornaliero: %.2f\n", stat->incasso_day);
    fprintf(file_stat, "Incasso totale: %.2f\n", stat->incasso_tot);
    fprintf(file_stat, "Incasso medio giornaliero: %.2f\n", stat->incasso_day_avg);
};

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
