#define _GNU_SOURCE

#include <ipc/semaphores.h>

#include <stdlib.h>
#include <errno.h>

#include <unistd.h>
#include <signal.h>
#include <sys/sem.h>

static void void_handler(int sig) {
    (void)sig;
}

int sem_create(int n, const char *key_path, char key_id) {
    if(n <= 0 || !key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return semget(key, n, IPC_CREAT | IPC_EXCL | 0660);
}

int sem_get(const char *key_path, char key_id) {
    if(!key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return semget(key, 1, 0);
}

semerr_t sem_set_value(int id, int i, int val) {
    if(id == -1 || i < 0 || val < 0) {
        return SEM_GENERIC_ERR;
    }

    union semun arg = {.val = val};

    if(semctl(id, i, SETVAL, arg) == -1) {
        if(errno == ERANGE) {
            return SEM_RANGE_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_set_all(int id, int num, int val) {
    if(id == -1 || num <= 0 || val < 0) {
        return SEM_GENERIC_ERR;
    }

    unsigned short *values = (unsigned short *)malloc(sizeof(unsigned short) * num);
    if(!values) {
        return SEM_MALLOC_ERR;
    }

    for(int k = 0; k < num; k++) {
        values[k] = val;
    }

    union semun arg = {.array = values};

    if(semctl(id, 0, SETALL, arg) == -1) {
        free(values);

        if(errno == ERANGE) {
            return SEM_RANGE_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    free(values);

    return SEM_SUCCESS;
}

semerr_t sem_wait_zero(int id, int i, int timeout_s){
    if(id == -1 || i < 0) {
        return SEM_GENERIC_ERR;
    }

    struct sembuf sops_attesa = {
        .sem_num = i,
        .sem_op = 0,
        .sem_flg = 0
    };

    struct sigaction sa, old_sa;
    unsigned int old_alarm;

    if(timeout_s >= 0) {
        sa.sa_handler = void_handler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;

        sigaction(SIGALRM, &sa, &old_sa);
        old_alarm = alarm(timeout_s);
    }

    semerr_t error = SEM_SUCCESS;
    if(semop(id, &sops_attesa, 1) == -1) {
        error = (errno == EINTR) ? SEM_TIMEOUT_ERR : SEM_GENERIC_ERR;
    }

    if(timeout_s >= 0) {
        alarm(0);
        sigaction(SIGALRM, &old_sa, NULL);

        if(old_alarm > 0) {
            alarm(old_alarm);
        }
    }

    return error;
}

semerr_t sem_lock(int id, int i) {
    if(id == -1 || i < 0) {
        return SEM_GENERIC_ERR;
    }

    struct sembuf sops_decremento = {
        .sem_op = -1,
        .sem_num = i,
        .sem_flg = 0
    };

    if(semop(id, &sops_decremento, 1) == -1) {
        if(errno == EINTR) {
            return SEM_INT_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_lock_nowait(int id, int i) {
    if(id == -1 || i < 0) {
        return SEM_GENERIC_ERR;
    }

    struct sembuf sops_decremento = {
        .sem_op = -1,
        .sem_num = i,
        .sem_flg = IPC_NOWAIT
    };

    if(semop(id, &sops_decremento, 1) == -1) {
        if(errno == EAGAIN) {
            return SEM_ZERO_VAL_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_release(int id, int i){
    if(id == -1 || i < 0) {
        return SEM_GENERIC_ERR;
    }

    struct sembuf sops_incremento = {
        .sem_op = 1,
        .sem_num = i,
        .sem_flg = 0
    };

    if(semop(id, &sops_incremento, 1) == -1) {
        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_check_zero_release_by(int id, int i, int val) {
    if(id == -1 || i < 0) {
        return SEM_GENERIC_ERR;
    }

    struct sembuf sops[2] = {
        {.sem_op = 0, .sem_num = i, .sem_flg = IPC_NOWAIT},
        {.sem_op = val, .sem_num = i, .sem_flg = 0}
    };

    if(semop(id, sops, 2) == -1) {
        if(errno == EAGAIN) {
            return SEM_ZERO_VAL_ERR;
        }
        if(errno == EINTR) {
            return SEM_INT_ERR;
        }

        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_get_value(int id, int i, int *value) {
    if(id == -1 || !value) {
        return SEM_GENERIC_ERR;
    }

    *value = semctl(id, i, GETVAL);
    if(*value == -1) {
        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}

semerr_t sem_destroy(int id){
    if(id == -1) {
        return SEM_NOTINIT_ERR;
    }

    if(semctl(id, 0, IPC_RMID) == -1) {
        return SEM_GENERIC_ERR;
    }

    return SEM_SUCCESS;
}
