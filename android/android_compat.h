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

#endif
