#ifndef __MESSAGE_QUEUE_H__
#define __MESSAGE_QUEUE_H__

#include <unistd.h>

struct mqueue_buf {
    long mtype;
    pid_t mpid;
};

int mqueue_create(const char *key_path, char key_id);
int mqueue_get(const char *key_path, char key_id);
int mqueue_send(int id, long type, pid_t pid);
int mqueue_receive(int id, long type, pid_t *pid);
int mqueue_destroy(int id);

#endif // __MESSAGE_QUEUE_H__
