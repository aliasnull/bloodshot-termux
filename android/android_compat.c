/* Android/bionic API-28 compatibility shims for Bloodshot. */
#define _GNU_SOURCE
#include "android_compat.h"
#include <errno.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>

#if __ANDROID_API__ < 30
int renameat2(int olddirfd, const char *oldpath, int newdirfd, const char *newpath,
              unsigned int flags) {
#ifdef __NR_renameat2
    return (int)syscall(__NR_renameat2, olddirfd, oldpath, newdirfd, newpath, flags);
#else
    (void)olddirfd; (void)oldpath; (void)newdirfd; (void)newpath; (void)flags;
    errno = ENOSYS;
    return -1;
#endif
}
#endif
