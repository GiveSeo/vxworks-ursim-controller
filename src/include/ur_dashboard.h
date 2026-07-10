/* Dashboard Server (TCP 29999) client. See docs/PROTOCOL.md. */
#ifndef _UR_DASHBOARD_H
#define _UR_DASHBOARD_H

#include <vxWorks.h>

#define UR_DASHBOARD_PORT       29999
#define UR_DASHBOARD_TIMEOUT_MS 5000
#define UR_DASHBOARD_LINE_MAX   256

typedef enum {
    UR_ROBOTMODE_UNKNOWN = 0,
    UR_ROBOTMODE_DISCONNECTED,
    UR_ROBOTMODE_CONFIRM_SAFETY,
    UR_ROBOTMODE_BOOTING,
    UR_ROBOTMODE_POWER_OFF,
    UR_ROBOTMODE_POWER_ON,
    UR_ROBOTMODE_IDLE,
    UR_ROBOTMODE_BACKDRIVE,
    UR_ROBOTMODE_RUNNING
} UR_ROBOTMODE;

typedef struct {
    int sock;
    char peerIp[64];
} UR_DASHBOARD_HANDLE;

STATUS urDashboardConnect(UR_DASHBOARD_HANDLE *pHandle, const char *ip);
STATUS urDashboardClose(UR_DASHBOARD_HANDLE *pHandle);

STATUS urDashboardPowerOn(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardPowerOff(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardBrakeRelease(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardLoadProgram(UR_DASHBOARD_HANDLE *pHandle, const char *name);
STATUS urDashboardPlay(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardStop(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardPause(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardCloseSafetyPopup(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardUnlockProtectiveStop(UR_DASHBOARD_HANDLE *pHandle);
STATUS urDashboardIsRunning(UR_DASHBOARD_HANDLE *pHandle, BOOL *pRunning);
STATUS urDashboardGetRobotMode(UR_DASHBOARD_HANDLE *pHandle, UR_ROBOTMODE *pMode);

/*
 * Send a raw dashboard command (without trailing '\n') and return the
 * single-line response in pResponse (must hold at least
 * UR_DASHBOARD_LINE_MAX bytes).
 */
STATUS urDashboardSendCommand(UR_DASHBOARD_HANDLE *pHandle, const char *cmd,
                               char *pResponse, size_t responseLen);

#endif /* _UR_DASHBOARD_H */
