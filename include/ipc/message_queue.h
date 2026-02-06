#ifndef __MESSAGE_QUEUE_H__
#define __MESSAGE_QUEUE_H__

#include <stdint.h>
#include <stddef.h>

#define MQUEUE_MAX_PAYLOAD_LEN 256

struct mqueue_buf {
    long type;
    uint8_t payload[MQUEUE_MAX_PAYLOAD_LEN];
};

// Enum per errori delle code
typedef enum {
    MQUEUE_SUCCESS = 0,
    MQUEUE_INT_ERR,
    MQUEUE_EMPTY_ERR,
    MQUEUE_NOTINIT_ERR,
    MQUEUE_GENERIC_ERR
} mqerr_t;

int mqueue_create(const char *key_path, char key_id);
int mqueue_get(const char *key_path, char key_id);
mqerr_t mqueue_send(int id, long type, const void *payload, size_t psize);
mqerr_t mqueue_receive(int id, long type, void *payload, size_t psize);
mqerr_t mqueue_broadcast(int id, long type, void *payload, size_t psize, int n);
mqerr_t mqueue_receive_nowait(int id, long type, void *payload, size_t psize);
mqerr_t mqueue_msg_count(int id, size_t *count);
mqerr_t mqueue_flush(int id);
mqerr_t mqueue_destroy(int id);

#endif // __MESSAGE_QUEUE_H__
