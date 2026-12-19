#include <pthread.h>
#include <cerrno>
#include <cstdlib>

static void require(bool ok) { if (!ok) std::abort(); }
static int expectedError;
static int launches;
static void *restore(void *state) { return state; }

static int launch(pthread_t *, const pthread_attr_t *attr, void *(*worker)(void *), void *state)
{
    int detach = 0;
    require(pthread_attr_getdetachstate(attr, &detach) == 0 && detach == PTHREAD_CREATE_DETACHED);
    require(worker == restore && state == &launches);
    ++launches;
    // On failure pthread_create leaves the thread ID undefined.
    return expectedError;
}

#define pthread_create launch
#include "../vendor/NickelHook/restore_thread.h"
#undef pthread_create

int main()
{
    expectedError = EAGAIN;
    require(nh_start_restore_thread(restore, &launches) == EAGAIN && launches == 1);
    expectedError = 0;
    require(nh_start_restore_thread(restore, &launches) == 0 && launches == 2);
}
