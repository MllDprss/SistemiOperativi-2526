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
