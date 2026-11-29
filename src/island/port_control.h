/***********************************************
 *
 * @File : port_control.h
 * @Purpose : Header file for the island port control
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 11/11/26
 *
 ***********************************************/
#ifndef CODE_PORT_CONTROL_H
#define CODE_PORT_CONTROL_H

// System Includes
#include <pthread.h>

#include "protocol.h"
#include "custom_io.h"

// Custom Type Definitions
typedef enum { PORT_OUT, PORT_QUEUED, PORT_DOCKED, PORT_GONE } tPortState;

typedef struct tPortShip {
    int nFd;
    char *psName;
    tPortState eState;
    struct tPortShip *pstNext;
} tPortShip;

typedef struct {
    pthread_mutex_t stMutex;
    int nDocks;
    int nDocked;
    tPortShip *pstFirst;
    tPortShip *pstLast;
} tPort;

//Prototypes
int portInit(tPort *pstPort, int nDocks);
void portShipInit(tPortShip *pstShip, int nFd);
tPortState portGetState(tPort *pstPort, tPortShip *pstShip);
int portArrive(tPort *pstPort, tPortShip *pstShip, char *psName);
tPortState portLeave(tPort *pstPort, tPortShip *pstShip, char **ppsNextName);
void portDestroy(tPort *pstPort);

#endif