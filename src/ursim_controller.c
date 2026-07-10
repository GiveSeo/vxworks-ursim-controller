/* Top-level controller task tying dashboard/secondary/rtde clients
 * together. See docs/ARCHITECTURE.md. */
#include <vxWorks.h>
#include <taskLib.h>
#include <logLib.h>
#include <sysLib.h>
#include <string.h>
#include <stdio.h>

#include "ursim_controller.h"
#include "ur_dashboard.h"
#include "ur_secondary.h"
#include "ur_rtde.h"

#define URSIM_DEMO_MOVEJ \
    "movej([0, -1.57, 0, -1.57, 0, 0], a=1.4, v=1.05)\n"

static char ursimTargetIp[64];

static STATUS waitForRunning(UR_DASHBOARD_HANDLE *pDash, int timeoutSec)
{
    int elapsed = 0;

    while (elapsed < timeoutSec)
    {
        UR_ROBOTMODE mode;

        if (urDashboardGetRobotMode(pDash, &mode) == OK &&
            mode == UR_ROBOTMODE_RUNNING)
            return OK;

        taskDelay(sysClkRateGet());
        elapsed++;
    }

    return ERROR;
}

static void ursimMonitorTask(void)
{
    UR_RTDE_HANDLE rtde;

    if (urRtdeConnect(&rtde, ursimTargetIp) != OK)
    {
        logMsg("ursim_controller: RTDE connect failed\n", 0, 0, 0, 0, 0, 0);
        return;
    }

    if (urRtdeStart(&rtde) != OK)
    {
        logMsg("ursim_controller: RTDE handshake failed\n", 0, 0, 0, 0, 0, 0);
        urRtdeClose(&rtde);
        return;
    }

    for (;;)
    {
        UR_RTDE_STATE state;

        taskDelay(sysClkRateGet() * URSIM_MONITOR_PERIOD_SEC);

        if (urRtdeGetState(&rtde, &state) != OK || !state.valid)
            continue;

        logMsg("ursim: t=%d.%03d q=[%d %d %d %d %d %d](mrad) mode=%d\n",
               (int)state.timestamp,
               (int)((state.timestamp - (int)state.timestamp) * 1000),
               (int)(state.actualQ[0] * 1000), (int)(state.actualQ[1] * 1000),
               (int)(state.actualQ[2] * 1000), (int)state.robotMode, 0, 0);
    }
}

static void ursimControllerTask(void)
{
    UR_DASHBOARD_HANDLE dash;
    UR_SECONDARY_HANDLE secondary;

    logMsg("ursim_controller: connecting to dashboard at %s\n",
           (int)ursimTargetIp, 0, 0, 0, 0, 0);

    if (urDashboardConnect(&dash, ursimTargetIp) != OK)
    {
        logMsg("ursim_controller: dashboard connect failed\n",
               0, 0, 0, 0, 0, 0);
        return;
    }

    if (urDashboardPowerOn(&dash) != OK ||
        urDashboardBrakeRelease(&dash) != OK)
    {
        logMsg("ursim_controller: power on / brake release failed\n",
               0, 0, 0, 0, 0, 0);
        urDashboardClose(&dash);
        return;
    }

    if (waitForRunning(&dash, URSIM_POWERON_TIMEOUT_SEC) != OK)
    {
        logMsg("ursim_controller: robot did not reach RUNNING within %d s\n",
               URSIM_POWERON_TIMEOUT_SEC, 0, 0, 0, 0, 0);
        urDashboardClose(&dash);
        return;
    }

    logMsg("ursim_controller: robot is RUNNING\n", 0, 0, 0, 0, 0, 0);
    urDashboardClose(&dash);

    if (taskSpawn("tUrsimMonitor", URSIM_CONTROLLER_TASK_PRIORITY + 1, 0,
                  URSIM_CONTROLLER_TASK_STACK_SIZE, (FUNCPTR)ursimMonitorTask,
                  0, 0, 0, 0, 0, 0, 0, 0, 0, 0) == TASK_ID_ERROR)
        logMsg("ursim_controller: failed to spawn monitor task\n",
               0, 0, 0, 0, 0, 0);

    if (urSecondaryConnect(&secondary, ursimTargetIp) != OK)
    {
        logMsg("ursim_controller: secondary interface connect failed\n",
               0, 0, 0, 0, 0, 0);
        return;
    }

    if (urSecondarySendScript(&secondary, URSIM_DEMO_MOVEJ) != OK)
        logMsg("ursim_controller: failed to send demo movej\n",
               0, 0, 0, 0, 0, 0);
    else
        logMsg("ursim_controller: demo movej sent\n", 0, 0, 0, 0, 0, 0);

    urSecondaryClose(&secondary);
}

STATUS ursimControllerStart(const char *ip)
{
    if (ip == NULL || strlen(ip) >= sizeof(ursimTargetIp))
        return ERROR;

    strncpy(ursimTargetIp, ip, sizeof(ursimTargetIp) - 1);
    ursimTargetIp[sizeof(ursimTargetIp) - 1] = '\0';

    return taskSpawn("tUrsimCtrl", URSIM_CONTROLLER_TASK_PRIORITY, 0,
                      URSIM_CONTROLLER_TASK_STACK_SIZE,
                      (FUNCPTR)ursimControllerTask, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                      0) == TASK_ID_ERROR
               ? ERROR
               : OK;
}
