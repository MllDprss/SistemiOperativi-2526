#ifndef __MESSAGE_QUEUE_H__
#define __MESSAGE_QUEUE_H__

#include <stdint.h>
#include <stddef.h>

// Lunghezza massima (byte) payload messaggio
#define MQUEUE_MAX_PAYLOAD_LEN 256

// Enum codici errori code messaggi
typedef enum {
    MQUEUE_SUCCESS = 0,
    MQUEUE_INT_ERR,
    MQUEUE_EMPTY_ERR,
    MQUEUE_NOTINIT_ERR,
    MQUEUE_SIZE_ERR,
    MQUEUE_GENERIC_ERR
} mqerr_t;

// Crea una coda messaggi IPC System V utilizzando la chiave specificata
int mqueue_create(const char *key_path, char key_id);

// Ricava l'id della coda messaggi dalla chiave specificata
int mqueue_get(const char *key_path, char key_id);

// Invia un messaggio nella coda
mqerr_t mqueue_send(int id, long type, const void *payload, size_t psize);

/**
 * Attende la ricezione di un messaggio dalla coda.
 * Se il tipo indicato e' < 0 il messaggi che si riceve
 * rispetta un ordine di priorita': priorita' <= abs(type)
 */
mqerr_t mqueue_receive(int id, long type, void *payload, size_t psize);

// Invia n messaggi in coda
mqerr_t mqueue_broadcast(int id, long type, void *payload, size_t psize, int n);

/**
 * Tenta di ricevere un messaggio dalla coda senza mettersi in attesa.
 * Se il tipo indicato e' < 0 il messaggi che si riceve rispetta un
 * ordine di priorita': priorita' <= abs(type)
 */
mqerr_t mqueue_receive_nowait(int id, long type, void *payload, size_t psize);

// Conta il numero di messaggi attualmente presenti nella coda
mqerr_t mqueue_msg_count(int id, size_t *count);

// Svuota la coda messaggi
mqerr_t mqueue_flush(int id);

// Libera la risorsa coda messaggi
mqerr_t mqueue_destroy(int id);

#endif // __MESSAGE_QUEUE_H__
