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

// Custom Type Definitions
typedef enum { PORT_OUT, PORT_QUEUED, PORT_DOCKED, PORT_GONE } tPortState;

//one ship in the port, also node of the waiting list
typedef struct tPortShip {
    int nFd; //to send DOCKED
    char *psName; //session frees it
    tPortState eState; //only with mutex locked
    struct tPortShip *pstNext; //next waiting ship
} tPortShip;

typedef struct {
    pthread_mutex_t stMutex; //for everything below
    int nDocks; //capacity
    int nDocked; //docks in use
    tPortShip *pstFirst; //first in queue
    tPortShip *pstLast; //last in queue
} tPort;

//Prototypes
int portInit(tPort *pstPort, int nDocks);
void portShipInit(tPortShip *pstShip, int nFd);
tPortState portGetState(tPort *pstPort, tPortShip *pstShip);
int portArrive(tPort *pstPort, tPortShip *pstShip, char *psName);
tPortState portLeave(tPort *pstPort, tPortShip *pstShip, char **ppsNextName);
void portDestroy(tPort *pstPort);

#endif