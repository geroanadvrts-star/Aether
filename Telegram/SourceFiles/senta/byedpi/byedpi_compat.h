/*
 * This file is part of Aether, a Telegram Desktop fork.
 * Minimal MSVC compatibility layer for embedded ByeDPI (ciadpi).
 */
#pragma once

#ifdef _MSC_VER

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WINSOCK_DEPRECATED_NO_WARNINGS
#define _WINSOCK_DEPRECATED_NO_WARNINGS
#endif

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifndef BYEDPI_SSIZE_T_DEFINED
#define BYEDPI_SSIZE_T_DEFINED
typedef ptrdiff_t ssize_t;
#endif

#ifndef strncasecmp
#define strncasecmp _strnicmp
#endif
#ifndef strcasecmp
#define strcasecmp _stricmp
#endif

#define no_argument 0
#define required_argument 1
#define optional_argument 2

struct option {
    const char *name;
    int has_arg;
    int *flag;
    int val;
};

static char *byedpi_optarg = NULL;
static int byedpi_optind = 1;
static int byedpi_opterr = 0;

static int byedpi_getopt_long_only(
        int argc,
        char *const argv[],
        const char *optstring,
        const struct option *longopts,
        int *longindex) {
    byedpi_optarg = NULL;
    while (byedpi_optind < argc) {
        const char *arg = argv[byedpi_optind];
        if (!arg || arg[0] != '-' || arg[1] == '\0') {
            byedpi_optind++;
            continue;
        }
        if (arg[1] == '-' && arg[2] == '\0') {
            byedpi_optind++;
            return -1;
        }
        const char *name = (arg[1] == '-') ? (arg + 2) : (arg + 1);
        const char *eq = strchr(name, '=');
        size_t name_len = eq ? (size_t)(eq - name) : strlen(name);

        if (longopts && (arg[1] == '-' || name_len > 1)) {
            for (int i = 0; longopts[i].name != NULL; i++) {
                size_t opt_len = strlen(longopts[i].name);
                while (opt_len > 0 && longopts[i].name[opt_len - 1] == ' ') {
                    opt_len--;
                }
                if (opt_len == name_len && strncmp(longopts[i].name, name, name_len) == 0) {
                    if (longindex) {
                        *longindex = i;
                    }
                    byedpi_optind++;
                    if (longopts[i].has_arg == required_argument) {
                        if (eq) {
                            byedpi_optarg = (char *)(eq + 1);
                        } else if (byedpi_optind < argc) {
                            byedpi_optarg = argv[byedpi_optind++];
                        } else {
                            return '?';
                        }
                    } else if (longopts[i].has_arg == optional_argument) {
                        if (eq) {
                            byedpi_optarg = (char *)(eq + 1);
                        }
                    }
                    if (longopts[i].flag) {
                        *longopts[i].flag = longopts[i].val;
                        return 0;
                    }
                    return longopts[i].val;
                }
            }
        }

        if (arg[1] != '-' && name_len >= 1) {
            char c = arg[1];
            const char *p = optstring ? strchr(optstring, c) : NULL;
            if (p) {
                int has_arg = 0;
                if (p[1] == ':') {
                    has_arg = (p[2] == ':') ? optional_argument : required_argument;
                }
                byedpi_optind++;
                if (has_arg == required_argument) {
                    if (arg[2] != '\0') {
                        byedpi_optarg = (char *)(arg + 2);
                    } else if (byedpi_optind < argc) {
                        byedpi_optarg = argv[byedpi_optind++];
                    } else {
                        return '?';
                    }
                } else if (has_arg == optional_argument) {
                    if (arg[2] != '\0') {
                        byedpi_optarg = (char *)(arg + 2);
                    }
                }
                return (unsigned char)c;
            }
        }

        byedpi_optind++;
        return '?';
    }
    return -1;
}

#define optarg byedpi_optarg
#define optind byedpi_optind
#define opterr byedpi_opterr
#define getopt_long_only byedpi_getopt_long_only

#endif
