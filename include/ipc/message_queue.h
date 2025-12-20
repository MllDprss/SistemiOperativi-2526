#define _GNU_SOURCE

#ifndef __MESSAGE_QUEUE_H__
#define __MESSAGE_QUEUE_H__

#define MAX_MESSAGE_LEN 256

struct mqueue_buf {
    long mtype;
    char mtext[MAX_MESSAGE_LEN];
};

int mqueue_create(const char *key_path, char key_id);
int mqueue_get(const char *key_path, char key_id);
int mqueue_send(int id, struct mqueue_buf *msg);
int mqueue_receive(int id, struct mqueue_buf *msg, long type);
int mqueue_destroy(int id);

#endif // __MESSAGE_QUEUE_H__
