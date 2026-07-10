/* Dashboard Server (TCP 29999) client. See docs/PROTOCOL.md. */
#include <vxWorks.h>
#include <sockLib.h>
#include <inetLib.h>
#include <ioLib.h>
#include <selectLib.h>
#include <string.h>
#include <stdio.h>
#include <errnoLib.h>

#include "ur_dashboard.h"

static STATUS waitReadable(int sock, int timeoutMs)
{
    fd_set readFds;
    struct timeval tv;

    FD_ZERO(&readFds);
    FD_SET(sock, &readFds);
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;

    if (select(sock + 1, &readFds, NULL, NULL, &tv) <= 0)
        return ERROR;

    return OK;
}

/* Read a single '\n'-terminated line, stripping the newline. */
static STATUS readLine(int sock, char *buf, size_t bufLen, int timeoutMs)
{
    size_t used = 0;

    if (bufLen == 0)
        return ERROR;

    while (used < bufLen - 1)
    {
        char c;
        int n;

        if (waitReadable(sock, timeoutMs) != OK)
            return ERROR;

        n = recv(sock, &c, 1, 0);
        if (n <= 0)
            return ERROR;

        if (c == '\n')
        {
            buf[used] = '\0';
            return OK;
        }
        if (c != '\r')
            buf[used++] = c;
    }

    buf[used] = '\0';
    return OK;
}

STATUS urDashboardConnect(UR_DASHBOARD_HANDLE *pHandle, const char *ip)
{
    struct sockaddr_in addr;

    if (pHandle == NULL || ip == NULL)
        return ERROR;

    memset(pHandle, 0, sizeof(*pHandle));
    strncpy(pHandle->peerIp, ip, sizeof(pHandle->peerIp) - 1);

    pHandle->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (pHandle->sock < 0)
        return ERROR;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(UR_DASHBOARD_PORT);
    addr.sin_len = (u_char)sizeof(addr);
    addr.sin_addr.s_addr = inet_addr((char *)ip);

    if (connect(pHandle->sock, (struct sockaddr *)&addr, sizeof(addr)) != OK)
    {
        close(pHandle->sock);
        pHandle->sock = -1;
        return ERROR;
    }

    /* URSim sends a greeting line ("Connected: Universal Robots ...")
     * right after accept(); consume it so it doesn't get mistaken for the
     * response to the first real command. */
    {
        char greeting[UR_DASHBOARD_LINE_MAX];
        (void)readLine(pHandle->sock, greeting, sizeof(greeting),
                        UR_DASHBOARD_TIMEOUT_MS);
    }

    return OK;
}

STATUS urDashboardClose(UR_DASHBOARD_HANDLE *pHandle)
{
    if (pHandle == NULL || pHandle->sock < 0)
        return ERROR;

    close(pHandle->sock);
    pHandle->sock = -1;
    return OK;
}

STATUS urDashboardSendCommand(UR_DASHBOARD_HANDLE *pHandle, const char *cmd,
                               char *pResponse, size_t responseLen)
{
    char line[UR_DASHBOARD_LINE_MAX];
    int len;

    if (pHandle == NULL || pHandle->sock < 0 || cmd == NULL)
        return ERROR;

    len = snprintf(line, sizeof(line), "%s\n", cmd);
    if (len < 0 || (size_t)len >= sizeof(line))
        return ERROR;

    if (send(pHandle->sock, line, (size_t)len, 0) != len)
        return ERROR;

    if (pResponse == NULL)
        return OK;

    return readLine(pHandle->sock, pResponse, responseLen,
                     UR_DASHBOARD_TIMEOUT_MS);
}

static STATUS sendSimple(UR_DASHBOARD_HANDLE *pHandle, const char *cmd)
{
    char resp[UR_DASHBOARD_LINE_MAX];

    return urDashboardSendCommand(pHandle, cmd, resp, sizeof(resp));
}

STATUS urDashboardPowerOn(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "power on");
}

STATUS urDashboardPowerOff(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "power off");
}

STATUS urDashboardBrakeRelease(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "brake release");
}

STATUS urDashboardLoadProgram(UR_DASHBOARD_HANDLE *pHandle, const char *name)
{
    char cmd[UR_DASHBOARD_LINE_MAX];

    if (name == NULL)
        return ERROR;

    snprintf(cmd, sizeof(cmd), "load %s", name);
    return sendSimple(pHandle, cmd);
}

STATUS urDashboardPlay(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "play");
}

STATUS urDashboardStop(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "stop");
}

STATUS urDashboardPause(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "pause");
}

STATUS urDashboardCloseSafetyPopup(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "close safety popup");
}

STATUS urDashboardUnlockProtectiveStop(UR_DASHBOARD_HANDLE *pHandle)
{
    return sendSimple(pHandle, "unlock protective stop");
}

STATUS urDashboardIsRunning(UR_DASHBOARD_HANDLE *pHandle, BOOL *pRunning)
{
    char resp[UR_DASHBOARD_LINE_MAX];

    if (pRunning == NULL)
        return ERROR;

    if (urDashboardSendCommand(pHandle, "running", resp, sizeof(resp)) != OK)
        return ERROR;

    /* Response looks like "Program running: true" / "... false" */
    *pRunning = (strstr(resp, "true") != NULL) ? TRUE : FALSE;
    return OK;
}

STATUS urDashboardGetRobotMode(UR_DASHBOARD_HANDLE *pHandle, UR_ROBOTMODE *pMode)
{
    char resp[UR_DASHBOARD_LINE_MAX];

    if (pMode == NULL)
        return ERROR;

    *pMode = UR_ROBOTMODE_UNKNOWN;

    if (urDashboardSendCommand(pHandle, "robotmode", resp, sizeof(resp)) != OK)
        return ERROR;

    /* Response looks like "Robotmode: RUNNING" */
    if (strstr(resp, "DISCONNECTED") != NULL)
        *pMode = UR_ROBOTMODE_DISCONNECTED;
    else if (strstr(resp, "CONFIRM_SAFETY") != NULL)
        *pMode = UR_ROBOTMODE_CONFIRM_SAFETY;
    else if (strstr(resp, "BOOTING") != NULL)
        *pMode = UR_ROBOTMODE_BOOTING;
    else if (strstr(resp, "POWER_OFF") != NULL)
        *pMode = UR_ROBOTMODE_POWER_OFF;
    else if (strstr(resp, "POWER_ON") != NULL)
        *pMode = UR_ROBOTMODE_POWER_ON;
    else if (strstr(resp, "IDLE") != NULL)
        *pMode = UR_ROBOTMODE_IDLE;
    else if (strstr(resp, "BACKDRIVE") != NULL)
        *pMode = UR_ROBOTMODE_BACKDRIVE;
    else if (strstr(resp, "RUNNING") != NULL)
        *pMode = UR_ROBOTMODE_RUNNING;

    return OK;
}
