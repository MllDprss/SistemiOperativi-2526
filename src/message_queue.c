#include <ipc/message_queue.h>

#include <string.h>

#include <errno.h>
#include <sys/msg.h>

// Struct gestione messaggi
struct mqueue_buf {
    long type;
    uint8_t payload[MQUEUE_MAX_PAYLOAD_LEN];
};

int mqueue_create(const char *key_path, char key_id) {
    if(!key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return msgget(key, IPC_CREAT | IPC_EXCL | 0660);
}

int mqueue_get(const char *key_path, char key_id) {
    if(!key_path) {
        return -1;
    }

    key_t key = ftok(key_path, key_id);
    if(key == -1) {
        return -1;
    }

    return msgget(key, 0);
}

mqerr_t mqueue_send(int id, long type, const void *payload, size_t psize) {
    if(id == -1 || type <= 0 || !payload) {
        return MQUEUE_GENERIC_ERR;
    }

    if(psize == 0 || psize > MQUEUE_MAX_PAYLOAD_LEN) {
        return MQUEUE_SIZE_ERR;
    }

    struct mqueue_buf msg;

    msg.type = type;
    memcpy(msg.payload, payload, psize);

    if(msgsnd(id, &msg, psize, 0) == -1) {
        return MQUEUE_GENERIC_ERR;
    }

    return MQUEUE_SUCCESS;
}

mqerr_t mqueue_receive(int id, long type, void *payload, size_t psize) {
    if(id == -1 || !payload) {
        return MQUEUE_GENERIC_ERR;
    }

    if(psize == 0 || psize > MQUEUE_MAX_PAYLOAD_LEN) {
        return MQUEUE_SIZE_ERR;
    }

    struct mqueue_buf msg;

    if(msgrcv(id, &msg, psize, type, 0) == -1) {
        if(errno == EINTR) {
            return MQUEUE_INT_ERR;
        }

        return MQUEUE_GENERIC_ERR;
    }

    memcpy(payload, msg.payload, psize);

    return MQUEUE_SUCCESS;
}

mqerr_t mqueue_broadcast(int id, long type, void *payload, size_t psize, int n) {
    if(id == -1 || type <= 0 || !payload || n <= 0) {
        return MQUEUE_GENERIC_ERR;
    }

    if(psize == 0 || psize > MQUEUE_MAX_PAYLOAD_LEN) {
        return MQUEUE_SIZE_ERR;
    }

    struct mqueue_buf msg;

    msg.type = type;
    memcpy(msg.payload, payload, psize);

    for(int i = 0; i < n; i++) {
        if(msgsnd(id, &msg, psize, 0) == -1) {
            return MQUEUE_GENERIC_ERR;
        }
    }

    return MQUEUE_SUCCESS;
}

mqerr_t mqueue_receive_nowait(int id, long type, void *payload, size_t psize) {
    if(id == -1 || !payload) {
        return MQUEUE_GENERIC_ERR;
    }

    if(psize == 0 || psize > MQUEUE_MAX_PAYLOAD_LEN) {
        return MQUEUE_SIZE_ERR;
    }

    struct mqueue_buf msg;

    if(msgrcv(id, &msg, psize, type, IPC_NOWAIT) == -1) {
        if(errno == ENOMSG) {
            return MQUEUE_EMPTY_ERR;
        }

        return MQUEUE_GENERIC_ERR;
    }

    memcpy(payload, msg.payload, psize);

    return MQUEUE_SUCCESS;
}

mqerr_t mqueue_msg_count(int id, size_t *count) {
    if(id == -1 || !count) {
        return MQUEUE_GENERIC_ERR;
    }

    struct msqid_ds buf;
    if(msgctl(id, IPC_STAT, &buf) == -1) {
        return MQUEUE_GENERIC_ERR;
    }

    *count = buf.msg_qnum;

    return MQUEUE_SUCCESS;
}

mqerr_t mqueue_flush(int id) {
    if(id == -1) {
        return MQUEUE_GENERIC_ERR;
    }

    struct mqueue_buf msg;

    while(msgrcv(id, &msg, 1, 0, IPC_NOWAIT | MSG_NOERROR) != -1);

    if(errno != ENOMSG) {
        return MQUEUE_GENERIC_ERR;
    }

    return MQUEUE_SUCCESS;
}

mqerr_t mqueue_destroy(int id) {
    if(id == -1) {
        return MQUEUE_NOTINIT_ERR;
    }

    if(msgctl(id, IPC_RMID, NULL) == -1) {
        return MQUEUE_GENERIC_ERR;
    }

    return MQUEUE_SUCCESS;
}
