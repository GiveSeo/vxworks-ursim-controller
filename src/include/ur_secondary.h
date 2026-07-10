/* Secondary Interface (TCP 30002) client — write-only URScript sender.
 * See docs/PROTOCOL.md. */
#ifndef _UR_SECONDARY_H
#define _UR_SECONDARY_H

#include <vxWorks.h>

#define UR_SECONDARY_PORT 30002

typedef struct {
    int sock;
} UR_SECONDARY_HANDLE;

STATUS urSecondaryConnect(UR_SECONDARY_HANDLE *pHandle, const char *ip);
STATUS urSecondaryClose(UR_SECONDARY_HANDLE *pHandle);

/* Sends 'script' as-is; caller is responsible for terminating it with a
 * newline so the controller treats it as a complete program. */
STATUS urSecondarySendScript(UR_SECONDARY_HANDLE *pHandle, const char *script);

#endif /* _UR_SECONDARY_H */
