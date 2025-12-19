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

int mqueue_send(int id, struct mqueue_buf *msg) {
    if(id == -1 || !msg) {
        return 0;
    }

    return (msgsnd(id, msg, sizeof(msg->mtext), 0) != -1);
}

int mqueue_receive(int id, struct mqueue_buf *msg, long type) {
    if(id == -1 || !msg || type <= 0) {
        return 0;
    }

    return (msgrcv(id, msg, sizeof(msg->mtext), type, 0) != -1);
}

int mqueue_destroy(int id) {
    if(id == -1) {
        return 0;
    }

    return (msgctl(id, IPC_RMID, NULL) != -1);
}
