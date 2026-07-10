/* RTDE (TCP 30004) client — read-only, fixed recipe.
 * Recipe: "timestamp,actual_q,robot_mode". See docs/PROTOCOL.md. */
#ifndef _UR_RTDE_H
#define _UR_RTDE_H

#include <vxWorks.h>
#include <semLib.h>
#include <taskLib.h>

#define UR_RTDE_PORT            30004
#define UR_RTDE_PROTOCOL_VERSION 2
#define UR_RTDE_TIMEOUT_MS      5000
#define UR_RTDE_TASK_PRIORITY   100
#define UR_RTDE_TASK_STACK_SIZE 20000

typedef struct {
    double  timestamp;
    double  actualQ[6];
    INT32   robotMode;
    BOOL    valid;      /* TRUE once at least one packet has been parsed */
} UR_RTDE_STATE;

typedef struct {
    int         sock;
    SEM_ID      lock;      /* protects state */
    UR_RTDE_STATE state;
    int         recvTaskId;
    volatile BOOL running; /* clear to ask the receive task to exit */
} UR_RTDE_HANDLE;

STATUS urRtdeConnect(UR_RTDE_HANDLE *pHandle, const char *ip);
STATUS urRtdeClose(UR_RTDE_HANDLE *pHandle);

/*
 * Runs the protocol-version / setup-outputs / start handshake and then
 * spawns a background task that keeps reading DATA_PACKAGE messages and
 * updating pHandle->state until urRtdeClose() is called.
 */
STATUS urRtdeStart(UR_RTDE_HANDLE *pHandle);

/* Thread-safe snapshot of the latest received state. */
STATUS urRtdeGetState(UR_RTDE_HANDLE *pHandle, UR_RTDE_STATE *pOut);

#endif /* _UR_RTDE_H */
