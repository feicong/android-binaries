#ifndef _LINUX_TYPES_H
#define _LINUX_TYPES_H

#if defined(_WIN32) || defined(__MINGW32__)
// Windows/MinGW specific types
typedef unsigned __int8 __u8;
typedef signed __int8 __s8;

typedef	signed   __int16	__s16;
typedef	unsigned __int16	__u16;

typedef	signed   __int32	__s32;
typedef	unsigned __int32	__u32;

typedef	signed   __int64	__s64;
typedef	unsigned __int64	__u64;

//typedef __u32 ino_t;
typedef __u32 dev_t;
typedef __u32 uid_t;
typedef __u32 gid_t;
#else
// Linux/Unix - use standard types
#include <stdint.h>
typedef uint8_t __u8;
typedef int8_t __s8;

typedef int16_t __s16;
typedef uint16_t __u16;

typedef int32_t __s32;
typedef uint32_t __u32;

typedef int64_t __s64;
typedef uint64_t __u64;

// On Linux, don't redefine system types
// dev_t, uid_t, gid_t are already defined in system headers
#endif

#endif /* _LINUX_TYPES_H */
