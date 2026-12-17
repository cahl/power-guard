#ifndef POWER_GUARD_LOGGING_H
#define POWER_GUARD_LOGGING_H

#include <os/log.h>
#include <stdarg.h>
#include <stdio.h>
#include <syslog.h>

/* Stable identity, independent of bundle IDs, service labels and host domains. */
#define POWER_GUARD_LOG_SUBSYSTEM "com.powerguard.agent"
#define POWER_GUARD_LOG_CATEGORY "protection"

static inline void power_guard_log(int priority, const char *format, ...) {
    static os_log_t logger = NULL;
    if (logger == NULL)
        logger = os_log_create(POWER_GUARD_LOG_SUBSYSTEM,
                               POWER_GUARD_LOG_CATEGORY);

    os_log_type_t type = OS_LOG_TYPE_DEFAULT;
    if (priority <= LOG_ERR)
        type = OS_LOG_TYPE_ERROR;
    else if (priority == LOG_INFO || priority == LOG_NOTICE)
        type = OS_LOG_TYPE_INFO;
    else if (priority == LOG_DEBUG)
        type = OS_LOG_TYPE_DEBUG;

    char message[2048];
    va_list arguments;
    va_start(arguments, format);
    (void)vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);
    os_log_with_type(logger, type, "%{public}s", message);
}

#endif
