/* Secondary Interface (TCP 30002) client — write-only URScript sender.
 * See docs/PROTOCOL.md. */
#include <vxWorks.h>
#include <sockLib.h>
#include <inetLib.h>
#include <ioLib.h>
#include <string.h>

#include "ur_secondary.h"

STATUS urSecondaryConnect(UR_SECONDARY_HANDLE *pHandle, const char *ip)
{
    struct sockaddr_in addr;

    if (pHandle == NULL || ip == NULL)
        return ERROR;

    memset(pHandle, 0, sizeof(*pHandle));

    pHandle->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (pHandle->sock < 0)
        return ERROR;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(UR_SECONDARY_PORT);
    addr.sin_len = (u_char)sizeof(addr);
    addr.sin_addr.s_addr = inet_addr((char *)ip);

    if (connect(pHandle->sock, (struct sockaddr *)&addr, sizeof(addr)) != OK)
    {
        close(pHandle->sock);
        pHandle->sock = -1;
        return ERROR;
    }

    return OK;
}

STATUS urSecondaryClose(UR_SECONDARY_HANDLE *pHandle)
{
    if (pHandle == NULL || pHandle->sock < 0)
        return ERROR;

    close(pHandle->sock);
    pHandle->sock = -1;
    return OK;
}

STATUS urSecondarySendScript(UR_SECONDARY_HANDLE *pHandle, const char *script)
{
    size_t len;
    ssize_t sent;

    if (pHandle == NULL || pHandle->sock < 0 || script == NULL)
        return ERROR;

    len = strlen(script);
    if (len == 0)
        return ERROR;

    sent = send(pHandle->sock, (char *)script, len, 0);
    return (sent == (ssize_t)len) ? OK : ERROR;
}
