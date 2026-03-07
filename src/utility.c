#define _GNU_SOURCE

#include <utility.h>

#include <stdarg.h>

#include <ipc/semaphores.h>

// Blocca il semaforo mutex dello standard output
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

int genera_valore_intervallo_percent(int val, int percent) {
    int valp = val + val * percent / 100.f;
    int valn = val - val * percent / 100.f;

    // 0 <> 32.000 % (valp + 1 - valn) = 0 <> (valp - valn) + valn = valn <> valp
    int x = (rand() % (valp + 1 - valn)) + valn;

    if(x <= 0) {
        x++;
    }

    return x;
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

    return ((uint64_t)ts.tv_sec) * 1000000000ULL + (uint64_t)ts.tv_nsec;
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
