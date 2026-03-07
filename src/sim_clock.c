#include <sim_clock.h>

#include <utility.h>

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
