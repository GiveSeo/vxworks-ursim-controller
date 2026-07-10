/* RTDE (TCP 30004) client — read-only, fixed recipe.
 * Protocol framing per UR RTDE Protocol v2, see docs/PROTOCOL.md. */
#include <vxWorks.h>
#include <sockLib.h>
#include <inetLib.h>
#include <ioLib.h>
#include <selectLib.h>
#include <taskLib.h>
#include <semLib.h>
#include <logLib.h>
#include <string.h>
#include <stdio.h>

#include "ur_rtde.h"

#define RTDE_CMD_REQUEST_PROTOCOL_VERSION 86  /* 'V' */
#define RTDE_CMD_CONTROL_PACKAGE_SETUP_OUTPUTS 79 /* 'O' */
#define RTDE_CMD_CONTROL_PACKAGE_START 83 /* 'S' */
#define RTDE_CMD_DATA_PACKAGE 85 /* 'U' */

#define RTDE_RECIPE_STR "timestamp,actual_q,robot_mode"
/* Payload size for one DATA_PACKAGE with the fixed recipe above:
 * recipe_id(1) + timestamp(8) + actual_q(6*8=48) + robot_mode(4) */
#define RTDE_RECIPE_PAYLOAD_LEN (1 + 8 + 48 + 4)

#define RTDE_MSG_MAX 512

static void packU16(unsigned char *buf, UINT16 v)
{
    buf[0] = (unsigned char)((v >> 8) & 0xff);
    buf[1] = (unsigned char)(v & 0xff);
}

static UINT16 unpackU16(const unsigned char *buf)
{
    return (UINT16)(((UINT16)buf[0] << 8) | buf[1]);
}

static void packDouble(unsigned char *buf, double v)
{
    UINT64 bits;
    int i;

    memcpy(&bits, &v, sizeof(bits));
    for (i = 0; i < 8; i++)
        buf[i] = (unsigned char)((bits >> (8 * (7 - i))) & 0xff);
}

static double unpackDouble(const unsigned char *buf)
{
    UINT64 bits = 0;
    double v;
    int i;

    for (i = 0; i < 8; i++)
        bits = (bits << 8) | buf[i];

    memcpy(&v, &bits, sizeof(v));
    return v;
}

static INT32 unpackI32(const unsigned char *buf)
{
    return (INT32)(((UINT32)buf[0] << 24) | ((UINT32)buf[1] << 16) |
                    ((UINT32)buf[2] << 8) | (UINT32)buf[3]);
}

static STATUS recvAll(int sock, unsigned char *buf, size_t len, int timeoutMs)
{
    size_t got = 0;

    while (got < len)
    {
        fd_set readFds;
        struct timeval tv;
        int n;

        FD_ZERO(&readFds);
        FD_SET(sock, &readFds);
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;

        if (select(sock + 1, &readFds, NULL, NULL, &tv) <= 0)
            return ERROR;

        n = recv(sock, (char *)(buf + got), len - got, 0);
        if (n <= 0)
            return ERROR;

        got += (size_t)n;
    }

    return OK;
}

/* Sends header (size + cmd) followed by payload. */
static STATUS rtdeSendMessage(int sock, unsigned char cmd,
                               const unsigned char *payload, size_t payloadLen)
{
    unsigned char msg[RTDE_MSG_MAX];
    UINT16 totalLen = (UINT16)(3 + payloadLen);

    if (3 + payloadLen > sizeof(msg))
        return ERROR;

    packU16(msg, totalLen);
    msg[2] = cmd;
    if (payloadLen > 0)
        memcpy(msg + 3, payload, payloadLen);

    return (send(sock, (char *)msg, totalLen, 0) == totalLen) ? OK : ERROR;
}

/* Reads one full message (header + payload) into buf, returns cmd and
 * payload length via out params. buf receives the payload only. */
static STATUS rtdeRecvMessage(int sock, unsigned char *pCmd,
                               unsigned char *payloadBuf, size_t payloadCap,
                               size_t *pPayloadLen, int timeoutMs)
{
    unsigned char header[3];
    UINT16 totalLen;
    size_t payloadLen;

    if (recvAll(sock, header, sizeof(header), timeoutMs) != OK)
        return ERROR;

    totalLen = unpackU16(header);
    if (totalLen < 3)
        return ERROR;

    payloadLen = (size_t)totalLen - 3;
    if (payloadLen > payloadCap)
        return ERROR;

    if (payloadLen > 0 &&
        recvAll(sock, payloadBuf, payloadLen, timeoutMs) != OK)
        return ERROR;

    *pCmd = header[2];
    *pPayloadLen = payloadLen;
    return OK;
}

STATUS urRtdeConnect(UR_RTDE_HANDLE *pHandle, const char *ip)
{
    struct sockaddr_in addr;

    if (pHandle == NULL || ip == NULL)
        return ERROR;

    memset(pHandle, 0, sizeof(*pHandle));
    pHandle->sock = -1;
    pHandle->recvTaskId = TASK_ID_ERROR;

    pHandle->lock = semMCreate(SEM_Q_PRIORITY | SEM_INVERSION_SAFE);
    if (pHandle->lock == SEM_ID_NULL)
        return ERROR;

    pHandle->sock = socket(AF_INET, SOCK_STREAM, 0);
    if (pHandle->sock < 0)
        goto fail;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(UR_RTDE_PORT);
    addr.sin_len = (u_char)sizeof(addr);
    addr.sin_addr.s_addr = inet_addr((char *)ip);

    if (connect(pHandle->sock, (struct sockaddr *)&addr, sizeof(addr)) != OK)
        goto fail;

    return OK;

fail:
    if (pHandle->sock >= 0)
        close(pHandle->sock);
    if (pHandle->lock != SEM_ID_NULL)
        semDelete(pHandle->lock);
    pHandle->sock = -1;
    pHandle->lock = SEM_ID_NULL;
    return ERROR;
}

STATUS urRtdeClose(UR_RTDE_HANDLE *pHandle)
{
    if (pHandle == NULL)
        return ERROR;

    pHandle->running = FALSE;

    if (pHandle->recvTaskId != TASK_ID_ERROR)
    {
        /* Give the receive task a chance to notice 'running' went false
         * and exit on its own before we pull the socket out from under
         * it. */
        taskDelay(sysClkRateGet() / 5);
        if (taskIdVerify(pHandle->recvTaskId) == OK)
            taskDelete(pHandle->recvTaskId);
        pHandle->recvTaskId = TASK_ID_ERROR;
    }

    if (pHandle->sock >= 0)
    {
        close(pHandle->sock);
        pHandle->sock = -1;
    }

    if (pHandle->lock != SEM_ID_NULL)
    {
        semDelete(pHandle->lock);
        pHandle->lock = SEM_ID_NULL;
    }

    return OK;
}

static STATUS rtdeNegotiateVersion(int sock)
{
    unsigned char payload[2];
    unsigned char respPayload[16];
    unsigned char cmd;
    size_t respLen;

    packU16(payload, UR_RTDE_PROTOCOL_VERSION);

    if (rtdeSendMessage(sock, RTDE_CMD_REQUEST_PROTOCOL_VERSION, payload,
                         sizeof(payload)) != OK)
        return ERROR;

    if (rtdeRecvMessage(sock, &cmd, respPayload, sizeof(respPayload),
                        &respLen, UR_RTDE_TIMEOUT_MS) != OK)
        return ERROR;

    if (cmd != RTDE_CMD_REQUEST_PROTOCOL_VERSION || respLen < 1 ||
        respPayload[0] == 0)
    {
        logMsg("ur_rtde: protocol version %d rejected by server\n",
               UR_RTDE_PROTOCOL_VERSION, 0, 0, 0, 0, 0);
        return ERROR;
    }

    return OK;
}

static STATUS rtdeSetupOutputs(int sock)
{
    unsigned char payload[8 + sizeof(RTDE_RECIPE_STR) - 1];
    unsigned char respPayload[128];
    unsigned char cmd;
    size_t respLen;
    double frequency = 125.0; /* URSim control loop rate */

    packDouble(payload, frequency);
    memcpy(payload + 8, RTDE_RECIPE_STR, sizeof(RTDE_RECIPE_STR) - 1);

    if (rtdeSendMessage(sock, RTDE_CMD_CONTROL_PACKAGE_SETUP_OUTPUTS, payload,
                         sizeof(payload)) != OK)
        return ERROR;

    if (rtdeRecvMessage(sock, &cmd, respPayload, sizeof(respPayload) - 1,
                        &respLen, UR_RTDE_TIMEOUT_MS) != OK)
        return ERROR;

    respPayload[respLen] = '\0';
    if (cmd != RTDE_CMD_CONTROL_PACKAGE_SETUP_OUTPUTS ||
        strstr((char *)respPayload, "NOT_FOUND") != NULL)
    {
        logMsg("ur_rtde: setup_outputs rejected: %s\n",
               (int)respPayload, 0, 0, 0, 0, 0);
        return ERROR;
    }

    return OK;
}

static STATUS rtdeStartStreaming(int sock)
{
    unsigned char respPayload[16];
    unsigned char cmd;
    size_t respLen;

    if (rtdeSendMessage(sock, RTDE_CMD_CONTROL_PACKAGE_START, NULL, 0) != OK)
        return ERROR;

    if (rtdeRecvMessage(sock, &cmd, respPayload, sizeof(respPayload),
                        &respLen, UR_RTDE_TIMEOUT_MS) != OK)
        return ERROR;

    if (cmd != RTDE_CMD_CONTROL_PACKAGE_START || respLen < 1 ||
        respPayload[0] == 0)
        return ERROR;

    return OK;
}

static void ursimRtdeRecvTask(UR_RTDE_HANDLE *pHandle)
{
    unsigned char payload[RTDE_MSG_MAX];

    while (pHandle->running)
    {
        unsigned char cmd;
        size_t payloadLen;

        if (rtdeRecvMessage(pHandle->sock, &cmd, payload, sizeof(payload),
                            &payloadLen, UR_RTDE_TIMEOUT_MS) != OK)
        {
            if (!pHandle->running)
                break;
            logMsg("ur_rtde: recv failed, stopping receive task\n",
                   0, 0, 0, 0, 0, 0);
            break;
        }

        if (cmd != RTDE_CMD_DATA_PACKAGE ||
            payloadLen < RTDE_RECIPE_PAYLOAD_LEN)
            continue;

        semTake(pHandle->lock, WAIT_FOREVER);

        /* payload[0] is the recipe id (unused, single recipe only) */
        pHandle->state.timestamp = unpackDouble(&payload[1]);
        {
            int i;

            for (i = 0; i < 6; i++)
                pHandle->state.actualQ[i] = unpackDouble(&payload[9 + i * 8]);
        }
        pHandle->state.robotMode = unpackI32(&payload[57]);
        pHandle->state.valid = TRUE;

        semGive(pHandle->lock);
    }
}

STATUS urRtdeStart(UR_RTDE_HANDLE *pHandle)
{
    if (pHandle == NULL || pHandle->sock < 0)
        return ERROR;

    if (rtdeNegotiateVersion(pHandle->sock) != OK)
        return ERROR;

    if (rtdeSetupOutputs(pHandle->sock) != OK)
        return ERROR;

    if (rtdeStartStreaming(pHandle->sock) != OK)
        return ERROR;

    pHandle->running = TRUE;
    pHandle->recvTaskId = taskSpawn("tUrRtdeRecv", UR_RTDE_TASK_PRIORITY, 0,
                                     UR_RTDE_TASK_STACK_SIZE,
                                     (FUNCPTR)ursimRtdeRecvTask,
                                     (_Vx_usr_arg_t)pHandle, 0, 0, 0, 0, 0, 0,
                                     0, 0, 0);
    if (pHandle->recvTaskId == TASK_ID_ERROR)
    {
        pHandle->running = FALSE;
        return ERROR;
    }

    return OK;
}

STATUS urRtdeGetState(UR_RTDE_HANDLE *pHandle, UR_RTDE_STATE *pOut)
{
    if (pHandle == NULL || pOut == NULL || pHandle->lock == SEM_ID_NULL)
        return ERROR;

    semTake(pHandle->lock, WAIT_FOREVER);
    *pOut = pHandle->state;
    semGive(pHandle->lock);

    return OK;
}
