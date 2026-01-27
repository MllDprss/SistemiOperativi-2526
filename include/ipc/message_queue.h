#ifndef __MESSAGE_QUEUE_H__
#define __MESSAGE_QUEUE_H__

#include <stdint.h>
#include <stddef.h>

#define MQUEUE_MAX_PAYLOAD_LEN 256

struct mqueue_buf {
    long type;
    uint8_t payload[MQUEUE_MAX_PAYLOAD_LEN];
};

int mqueue_create(const char *key_path, char key_id);
int mqueue_get(const char *key_path, char key_id);
int mqueue_send(int id, long type, const void *payload, size_t psize);
int mqueue_receive(int id, long type, void *payload, size_t psize);
int mqueue_destroy(int id);

#endif // __MESSAGE_QUEUE_H__
