/***********************************************
 *
 * @File : island_service.h
 * @Purpose : Header file for the island service
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 11/11/26
 *
 ***********************************************/
#ifndef CODE_ISLAND_SERVICE_H
#define CODE_ISLAND_SERVICE_H

// Proj Includes
#include "port_control.h"
#include "protocol.h"
#include "socket_utils.h"
#include "island_stock.h"
#include "custom_io.h"
#include "port_config.h"
#include "file_transfer.h"

// Custom Type Definitions
typedef struct {
    int nFd;
    tPort *pstPort; //shared
    tStock *pstStock; //shared, has own mutex
    const tIsland *pstIsland; //read only
    const char *psIslandName;
    char *psShipName; //set on arrive
    tPortShip stShip; //this ship in the port
} tIslandSession;

//Prototypes
void serveShip(tIslandSession *pstSession);

#endif