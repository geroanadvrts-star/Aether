/*
 * This file is part of Aether, a Telegram Android fork.
 * JNI bridge for embedded ByeDPI (ciadpi) local SOCKS5 proxy.
 */
#include <jni.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <android/log.h>

#include "proxy.h"

#define BYEDPI_LOG_TAG "AetherByeDPI"

static pthread_mutex_t g_start_mutex = PTHREAD_MUTEX_INITIALIZER;

JNIEXPORT jint JNICALL
Java_com_aether_senta_LocalDpiProxyManager_nativeStart(JNIEnv *env, jclass clazz, jobjectArray jargs) {
    (void)clazz;
    if (jargs == NULL) {
        return -1;
    }

    jsize argc = (*env)->GetArrayLength(env, jargs);
    if (argc <= 0 || argc > 128) {
        return -1;
    }

    char **argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
    if (!argv) {
        return -1;
    }

    for (jsize i = 0; i < argc; i++) {
        jstring jstr = (jstring)(*env)->GetObjectArrayElement(env, jargs, i);
        if (jstr != NULL) {
            const char *utf = (*env)->GetStringUTFChars(env, jstr, NULL);
            if (utf != NULL) {
                argv[i] = strdup(utf);
                (*env)->ReleaseStringUTFChars(env, jstr, utf);
            }
            (*env)->DeleteLocalRef(env, jstr);
        }
        if (argv[i] == NULL) {
            argv[i] = strdup("");
        }
    }

    pthread_mutex_lock(&g_start_mutex);
    __android_log_print(ANDROID_LOG_INFO, BYEDPI_LOG_TAG, "Starting ByeDPI proxy with %d args", (int)argc);
    int status = start_byedpi_proxy((int)argc, argv);
    __android_log_print(ANDROID_LOG_INFO, BYEDPI_LOG_TAG, "ByeDPI proxy exited with status %d", status);
    pthread_mutex_unlock(&g_start_mutex);

    for (jsize i = 0; i < argc; i++) {
        free(argv[i]);
    }
    free(argv);

    return (jint)status;
}

JNIEXPORT void JNICALL
Java_com_aether_senta_LocalDpiProxyManager_nativeStop(JNIEnv *env, jclass clazz) {
    (void)env;
    (void)clazz;
    __android_log_print(ANDROID_LOG_INFO, BYEDPI_LOG_TAG, "Stopping ByeDPI proxy");
    stop_byedpi_proxy();
}

JNIEXPORT jboolean JNICALL
Java_com_aether_senta_LocalDpiProxyManager_nativeIsRunning(JNIEnv *env, jclass clazz) {
    (void)env;
    (void)clazz;
    return is_byedpi_proxy_running() ? JNI_TRUE : JNI_FALSE;
}
