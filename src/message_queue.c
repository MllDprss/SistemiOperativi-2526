#include <ipc/message_queue.h>

#include <stddef.h>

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

    return msgget(key, 0660);
}

int mqueue_send(int id, long type, pid_t pid) {
    if(id == -1 || type <= 0) {
        return 0;
    }

    struct mqueue_buf msg = {
        .mtype = type,
        .mpid = pid
    };

    return (msgsnd(id, &msg, sizeof(msg.mpid), 0) != -1);
}

int mqueue_receive(int id, long type, pid_t *pid) {
    if(id == -1 || type <= 0 || !pid) {
        return 0;
    }

    struct mqueue_buf msg;

    if(msgrcv(id, &msg, sizeof(msg.mpid), type, 0) == -1) {
        return 0;
    }

    *pid = msg.mpid;

    return 1;
}

int mqueue_destroy(int id) {
    if(id == -1) {
        return 0;
    }

    return (msgctl(id, IPC_RMID, NULL) != -1);
}
