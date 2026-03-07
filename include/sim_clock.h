#ifndef __SIM_CLOCK_H__
#define __SIM_CLOCK_H__

#include <stdint.h>

// Struct dell'orologio della simulazione
typedef struct SimClock {
    uint64_t clock;
    int day;
    uint64_t n_nano_secs;
} SimClock;

// Imposta il valore dell'orologio nel formato 24 specificato
void set_clock_time(SimClock *clock, int hh, int mm);

// Confronta il clock corrente con un orario specifico (hh:mm)
// Ritorna: -1 se clock < hh:mm, 0 se uguale, 1 se clock > hh:mm
int compare_clock_time(const SimClock *clock, int hh, int mm);

// Verifica se il clock e' in un range temporale e se e' multiplo di mm minuti
// mm: controllo multiplo di minuti (es: ogni 10 minuti)
// shh:smm - ehh:emm: range orario di inizio e fine
int in_range_clock_time(const SimClock *clock, int mm, int shh, int smm, int ehh, int emm);

// Avanza il clock di un minuto simulato, gestendo il cambio giorno
void step_clock_time(SimClock *clock);

// Estrae i minuti nel formato 24 ore dall'orologio
int get_clock_minutes(const SimClock *clock);

// Estrae l'ora nel formato 24 ore dall'orologio
int get_clock_hours(const SimClock *clock);

#endif // __SIM_CLOCK_H__
