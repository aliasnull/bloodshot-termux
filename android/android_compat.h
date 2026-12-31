#ifndef BLOODSHOT_ANDROID_COMPAT_H
#define BLOODSHOT_ANDROID_COMPAT_H
/* Force-included into every Bloodshot C source compiled for android-arm64.
   Declares Linux/bionic API gaps that Termux's API-28 headers omit. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>

#ifndef RENAME_NOREPLACE
#define RENAME_NOREPLACE (1 << 0)
#endif

#ifndef __ANDROID_API__
#define __ANDROID_API__ 28
#endif

#if __ANDROID_API__ < 30
int renameat2(int olddirfd, const char *oldpath, int newdirfd, const char *newpath,
              unsigned int flags);
#endif

#if __ANDROID_API__ < 29
/* bionic only exposes timespec_get() from API 29; used by src/linux/trace/vk. */
#ifndef TIME_UTC
#define TIME_UTC 1
#endif
static inline int timespec_get(struct timespec *ts, int base) {
  if (!ts || base != TIME_UTC) return 0;
  return clock_gettime(CLOCK_REALTIME, ts) == 0 ? base : 0;
}
#endif

#endif
