/* tests/subsync: no threads in the test. pthread_create fails, so subsync.c runs each job on the caller's thread (its
   start() falls back to that) and the answer is there when subsync_start returns */
#ifndef SB_FAKE_PTHREAD_H
#define SB_FAKE_PTHREAD_H
typedef int pthread_mutex_t; typedef int pthread_t;
#define PTHREAD_MUTEX_INITIALIZER 0
static inline int pthread_mutex_init(pthread_mutex_t *m, const void *a) { (void)a; *m = 0; return 0; }
static inline int pthread_mutex_lock(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_unlock(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_mutex_destroy(pthread_mutex_t *m) { (void)m; return 0; }
static inline int pthread_create(pthread_t *t, const void *a, void *(*fn)(void *), void *arg) { (void)t; (void)a; (void)fn; (void)arg; return 1; }
static inline int pthread_detach(pthread_t t) { (void)t; return 0; }
#endif
