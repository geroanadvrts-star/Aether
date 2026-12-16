#include <stdio.h>
#include <errno.h>

#ifdef _WIN32
    #include <winsock2.h>
#endif
#if defined(ANDROID_APP) || defined(__ANDROID__)
    #include <android/log.h>
#endif

#ifdef _WIN32
#define get_e() \
    unie(WSAGetLastError())
#else
#define get_e() \
    errno
#endif

#ifdef _WIN32
    #define uniperror(str) \
        fprintf(stderr, "%s: %d\n", str, GetLastError())
#else
    #if defined(ANDROID_APP) || defined(__ANDROID__)
    #define uniperror(str) \
        __android_log_print(ANDROID_LOG_ERROR, "AetherByeDPI", \
            "%s: %s\n", str, strerror(errno))
    #else
    #define uniperror(str) \
        perror(str)
    #endif
#endif

static inline int unie(int e)
{
    #ifdef _WIN32
    switch (e) {
        case WSAEWOULDBLOCK:
            return EAGAIN;
        case WSAETIMEDOUT:
            return ETIMEDOUT;
        case WSAENETUNREACH:
            return ENETUNREACH;
        case WSAEHOSTUNREACH:
            return EHOSTUNREACH;
        case WSAECONNREFUSED:
            return ECONNREFUSED;
        case WSAECONNRESET:
            return ECONNRESET;
    }
    #endif
    return e;
}

#if defined(ANDROID_APP) || defined(__ANDROID__)
    #define LOG_E ANDROID_LOG_ERROR
    #define LOG_S ANDROID_LOG_DEBUG
    #define LOG_L ANDROID_LOG_VERBOSE
    #define LOG(s, str, ...) \
        do { if ((s) == ANDROID_LOG_ERROR || params.debug > 0) \
            __android_log_print(s, "AetherByeDPI", str, ##__VA_ARGS__); } while (0)
#else
    #define LOG_E -1
    #define LOG_S 1
    #define LOG_L 2
    #define LOG(s, str, ...) \
        if (params.debug >= s) \
            fprintf(stderr, str, ##__VA_ARGS__)
#endif
