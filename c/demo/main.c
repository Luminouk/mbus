#include "control_dds_prot.h"

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void *thread_pub(void *arg)
{
    while (1) {
        control_dds_write_control_test();
        sleep(1);
        control_dds_write_debug_test();
        sleep(1);
    }
}

void *thread_sub(void *arg)
{
    while (1) {
        control_dds_read_control();
    }
}

int main(int argc, char *argv[])
{
    pthread_t th_pub, th_sub;
    int ret = 0;

    ret = control_dds_init();
    if (ret != 0) {
        fprintf(stderr, "Failed to initialize control DDS, error code=%d\n", ret);
        return -1;
    }

    pthread_create(&th_pub, NULL, thread_pub, NULL);
    pthread_create(&th_sub, NULL, thread_sub, NULL);

    while (1) {
        sleep(1);
    }
    return 0;
}