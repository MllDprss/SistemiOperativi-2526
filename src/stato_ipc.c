/*#include <utility.h>
#include <stazione_distribuzione.h>

#include <ipc/message_queue.h>
#include <ipc/semaphores.h>
#include <ipc/shared_memory.h>

shmem_seg mem = {-1, (void *)-1, 0, -1};
Stazione s[4];

Stazione old[4];

int main(void) {
    while(shmem_get_ro("./input/token.key", ID_SHMEM_STAZIONI, &mem) != SHM_SUCCESS);

    for(;;) {
        if(shmem_read(s, 4, sizeof(Stazione), &mem) != SHM_SUCCESS) {
            break;
        }

        if(memcmp(old, s, sizeof(Stazione) * 4) == 0) {
            continue;
        }

        memcpy(old, s, sizeof(Stazione) * 4);

        printf("\nPRIMI:\n");
        for(int k = 0; k < s[0].num_piatti; k++) {
            printf("%3d ", s[0].quant[k]);
        }
        printf("\nSECONDI:\n");
        for(int k = 0; k < s[1].num_piatti; k++) {
            printf("%3d ", s[1].quant[k]);
        }
        printf("\nDESSERT:\n");
        for(int k = 0; k < s[2].num_dolci; k++) {
            printf("%3d ", s[2].quant_dolci[k]);
        }
        for(int k = 0; k < s[2].num_caffe; k++) {
            printf("%3d ", s[2].quant_caffe[k]);
        }

        printf("\nCASSA: $ %.2f\n", s[3].ricavo_totale);
    }

    return 0;
}*/