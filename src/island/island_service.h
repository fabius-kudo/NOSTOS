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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Proj Includes
#include "port_control.h"
#include "protocol.h"
#include "socket_utils.h"
#include "island_stock.h"
#include "custom_io.h"
#include "port_config.h"
#include "file_transfer.h"

#define MAP_PRICE 50

// Custom Type Definitions
typedef struct {
    int nFd;
    tPort *pstPort;
    tStock *pstStock;
    const tIsland *pstIsland;
    const char *psIslandName;
    char *psShipName;
    tPortShip stShip;
} tIslandSession;

//Prototypes
void serveShip(tIslandSession *pstSession);

#endif