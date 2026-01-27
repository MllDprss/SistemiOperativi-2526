#include <ipc/message_queue.h>

#include <string.h>

#include <sys/msg.h>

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

int mqueue_send(int id, long type, const void *payload, size_t psize) {
    if(id == -1 || type <= 0 || !payload) {
        return 0;
    }

    if(psize == 0 || psize > MQUEUE_MAX_PAYLOAD_LEN) {
        return 0;
    }

    struct mqueue_buf msg;

    msg.type = type;
    memcpy(msg.payload, payload, psize);

    return (msgsnd(id, &msg, psize, 0) != -1);
}

int mqueue_receive(int id, long type, void *payload, size_t psize) {
    if(id == -1 || type <= 0 || !payload) {
        return 0;
    }

    if(psize == 0 || psize > MQUEUE_MAX_PAYLOAD_LEN) {
        return 0;
    }

    struct mqueue_buf msg;

    if(msgrcv(id, &msg, psize, type, 0) == -1) {
        return 0;
    }

    memcpy(payload, msg.payload, psize);

    return 1;
}

int mqueue_destroy(int id) {
    if(id == -1) {
        return 0;
    }

    return (msgctl(id, IPC_RMID, NULL) != -1);
}
