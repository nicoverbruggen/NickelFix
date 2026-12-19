#pragma once
#include <pthread.h>

// The worker owns the failsafe state only after a successful launch.
static inline int nh_start_restore_thread(void *(*restore)(void *), void *state) {
    pthread_attr_t attr;
    int error = pthread_attr_init(&attr);
    if (error) return error;
    error = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    if (!error) {
        pthread_t thread;
        error = pthread_create(&thread, &attr, restore, state);
    }
    pthread_attr_destroy(&attr);
    return error;
}
