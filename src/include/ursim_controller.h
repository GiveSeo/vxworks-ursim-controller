/* Top-level controller task tying dashboard/secondary/rtde clients
 * together. See docs/ARCHITECTURE.md. */
#ifndef _URSIM_CONTROLLER_H
#define _URSIM_CONTROLLER_H

#include <vxWorks.h>

#define URSIM_CONTROLLER_TASK_PRIORITY   105
#define URSIM_CONTROLLER_TASK_STACK_SIZE 20000
#define URSIM_POWERON_TIMEOUT_SEC        30
#define URSIM_MONITOR_PERIOD_SEC         1

/*
 * Entry point meant to be called from the VxWorks kernel shell:
 *
 *   -> ursimControllerStart("127.0.0.1")
 *
 * Spawns the controller task and returns immediately (OK if the task was
 * spawned, ERROR otherwise -- does not reflect whether the sequence below
 * actually succeeds, check the console log for that).
 *
 * The spawned task:
 *   1. connects to the Dashboard Server, powers on and releases the
 *      brakes, then polls robotmode until it reaches RUNNING (or times
 *      out after URSIM_POWERON_TIMEOUT_SEC seconds)
 *   2. connects to RTDE and starts streaming joint state, logging it
 *      every URSIM_MONITOR_PERIOD_SEC seconds
 *   3. connects to the Secondary Interface and sends a demo movej
 */
STATUS ursimControllerStart(const char *ip);

#endif /* _URSIM_CONTROLLER_H */
