/***********************************************
 *
 * @File : ship_actions.c
 * @Purpose : Handlers for the Odysseus terminal commands. Each handler checks
 *            that the command makes sense in the ship's current state, talks
 *            to Ithaca or to the docked island when needed, updates the ship
 *            and prints the result.
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 1/11/26
 *
 ***********************************************/

#define _GNU_SOURCE
#include "ship_actions.h"

/***********************************************
 * @Name: sayError
 * @Def: Prints "Error: <reason>" on the terminal.
 * @Arg: In: psReason text of the error (often the reason sent by a server)
 * @Ret: None.
 ***********************************************/
void sayError(const char *psReason) {
    char *psMsg = NULL;
    if (asprintf(&psMsg, "Error: %s\n", psReason) < 0) {
        psMsg = NULL; //asprintf failed
    }
    printAndFree(psMsg);
}

/***********************************************
 * @Name: reportLost
 * @Def: Explains why a connection ended in the middle of an operation:
 *       stopped with CTRL+C, or lost.
 * @Arg: In: pstShip ship state (holds the stop flag)
 *       In: psWho who the connection was with
 * @Ret: None.
 ***********************************************/
void reportLost(const tShip *pstShip, const char *psWho) {
    char *psMsg = NULL;

    if (pstShip->pnStop != NULL && *pstShip->pnStop) {
        printF("\nTransfer interrupted. Nothing has been accepted.\n");
        return;
    }
    if (asprintf(&psMsg, "Error: connection to %s lost.\n", psWho) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
}

/***********************************************
 * @Name: saveState
 * @Def: Saves the progress of the ship after a change, so a later execution
 *       can continue from here. Only warns if it fails: the change itself
 *       has already happened.
 * @Arg: In: pstShip ship state
 * @Ret: None.
 ***********************************************/
void saveState(const tShip *pstShip) {
    if (saveShipState(pstShip) != 0) {
        printF("Warning: the progress of the ship could not be saved.\n");
    }
}

/***********************************************
 * @Name: setLocation
 * @Def: Replaces the ship's current location with a heap copy of the name.
 * @Arg: In/Out: pstShip ship to update
 *       In: psName new location
 * @Ret: 0 on success, -1 if memory could not be allocated (location unchanged).
 ***********************************************/
int setLocation(tShip *pstShip, const char *psName) {
    char *psCopy = dupString(psName);
    if (psCopy == NULL) {
        return -1;
    }
    free(pstShip->psLocation);
    pstShip->psLocation = psCopy;
    return 0;
}

/***********************************************
 * @Name: setVoyage
 * @Def: Stores the voyage accepted at Ithaca as the ship's active voyage,
 *       replacing any previous one. The strings are copied.
 * @Arg: In/Out: pstShip ship to update
 *       In: nId voyage identifier
 *       In: psObject object to transport
 *       In: psDest destination island
 *       In: nReward gold paid on completion
 * @Ret: 0 on success, -1 if memory could not be allocated (voyage unchanged).
 ***********************************************/
int setVoyage(tShip *pstShip, int nId, const char *psObject, const char *psDest, int nReward) {
    char *psObjCopy = dupString(psObject);
    char *psDestCopy = dupString(psDest);

    if (psObjCopy == NULL || psDestCopy == NULL) {
        free(psObjCopy);
        free(psDestCopy);
        return -1;
    }

    //release previous voyage's strings
    free(pstShip->stVoyage.psObject);
    free(pstShip->stVoyage.psDestination);
    free(pstShip->stVoyage.psObjectPath);
    free(pstShip->stVoyage.psSignedPath);

    //reset paths from old voyage
    pstShip->stVoyage.psObjectPath = NULL;
    pstShip->stVoyage.psSignedPath = NULL;
    pstShip->stVoyage.nDelivered = 0;

    //store new voyage data
    pstShip->stVoyage.nId = nId;
    pstShip->stVoyage.psObject = psObjCopy;
    pstShip->stVoyage.psDestination = psDestCopy;
    pstShip->stVoyage.nReward = nReward;
    pstShip->nHasVoyage = 1;
    return 0;
}

/***********************************************
 * @Name: clearVoyage
 * @Def: Forgets the active voyage and frees its strings.
 * @Arg: In/Out: pstShip ship to update
 * @Ret: None.
 ***********************************************/
void clearVoyage(tShip *pstShip) {
    free(pstShip->stVoyage.psObject);
    free(pstShip->stVoyage.psDestination);
    free(pstShip->stVoyage.psObjectPath);
    free(pstShip->stVoyage.psSignedPath);
    memset(&pstShip->stVoyage, 0, sizeof(pstShip->stVoyage));
    pstShip->nHasVoyage = 0;
}

/***********************************************
 * @Name: isStranded
 * @Def: Checks whether the ship can no longer continue: no gold, no
 *       provisions and no delivered object waiting for its reward.
 * @Arg: In: pstShip ship state
 * @Ret: 1 if the ship is stranded, 0 otherwise.
 ***********************************************/
int isStranded(const tShip *pstShip) {
    int nCanClaim = pstShip->nHasVoyage && pstShip->stVoyage.nDelivered;

    return pstShip->nMoney <= 0 && totalProvisions(pstShip) <= 0 && !nCanClaim;
}

/***********************************************
 * @Name: releaseShip
 * @Def: Closes any open connection and frees everything the ship owns:
 *       location, voyage, known islands and routes, and the parsed config.
 *       The ship is left zeroed with both sockets set to -1.
 * @Arg: In/Out: pstShip ship to release
 * @Ret: None.
 ***********************************************/
void releaseShip(tShip *pstShip) {
    //close sockets
    closeSocket(&pstShip->nIthacaFd);
    closeSocket(&pstShip->nIslandFd);

    //free ship memory
    free(pstShip->psLocation);
    free(pstShip->stVoyage.psObject);
    free(pstShip->stVoyage.psDestination);
    free(pstShip->stVoyage.psObjectPath);
    free(pstShip->stVoyage.psSignedPath);

    //free island data
    for (int i = 0; i < pstShip->nNumIslands; i++) {
        free(pstShip->pstIslands[i].sName);
        free(pstShip->pstIslands[i].sIp);
    }
    free(pstShip->pstIslands);

    //free route data
    for (int i = 0; i < pstShip->nNumRoutes; i++) {
        free(pstShip->pstRoutes[i].sA);
        free(pstShip->pstRoutes[i].sB);
    }
    free(pstShip->pstRoutes);

    freeOdysseus(&pstShip->stConfig);
    memset(pstShip, 0, sizeof(*pstShip));
    pstShip->nIthacaFd = -1;
    pstShip->nIslandFd = -1;
}

/***********************************************
 * @Name: leaveCurrentPort
 * @Def: Leaves wherever the ship is connected: sends DISCONNECT (0x05) to
 *       Ithaca or LEAVE (0x16) to the island, waits for the
 *       confirmation and closes the socket. The ship leaves even if the
 *       confirmation never arrives.
 * @Arg: In/Out: pstShip ship that leaves
 * @Ret: None.
 ***********************************************/
void leaveCurrentPort(tShip *pstShip) {
    tFrame stReply;
    int *pnFd;
    unsigned char ucType;

    if (pstShip->nIthacaFd >= 0) {  //leave ithaca
        pnFd = &pstShip->nIthacaFd;
        ucType = TYPE_DISCONNECT;
    } else if (pstShip->nIslandFd >= 0) {   //leave island
        pnFd = &pstShip->nIslandFd;
        ucType = TYPE_ISLAND_LEAVE;
    } else {
        // already at sea
        return;
    }

    if (sendFrame(*pnFd, ucType, FLAG_REQUEST, NULL, 0) == 0) {
        recvFrame(*pnFd, &stReply); // wait for the confirmation
    }
    closeSocket(pnFd);
}

// ---------- commands ---------

/***********************************************
 * @Name: cmdConnectIthaca
 * @Def: CONNECT ITHACA. If the ship is docked at an island it leaves it
 *       first, then connects to Ithaca and identifies itself by name.
 * @Arg: In/Out: pstShip ship state
 *       In: nArgc, ppsArgv unused (the command takes no arguments)
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdConnectIthaca(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;

    tFrame stReply;
    char sData[FRAME_DATA_SIZE + 1];

    if (pstShip->nIthacaFd >= 0) {
        printF("Already connected to Ithaca\n");
        return 0;
    }

    //leave island before going ithaca
    if (pstShip->nIslandFd >= 0) {
        char *psMsg = NULL;
        if (asprintf(&psMsg, "Leaving %s...\nReturning directly to Ithaca...\n",
                    pstShip->psLocation ? pstShip->psLocation : "port") < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
        leaveCurrentPort(pstShip);
    }

    int nFd = connectToServer(pstShip->stConfig.psIthacaIp, pstShip->stConfig.nIthacaPort);
    if (nFd < 0) {
        printE("Error: cannot reach Ithaca.\n");
        return -1;
    }

    //send connection frame and get response
    if (sendFrame(nFd, TYPE_CONNECT_ITHACA, FLAG_REQUEST, pstShip->stConfig.psName, (int)strlen(pstShip->stConfig.psName)) != 0
            || recvFrame(nFd, &stReply) != 1) {
        printE("Error: connection to Ithaca lost.\n");
        closeSocket(&nFd);
        return -1;
    }

    if (stReply.ucFlags != FLAGS_OK) {
        frameDataToString(&stReply, sData, sizeof(sData));
        sayError(sData);    //error from ithaca
        closeSocket(&nFd);
        return -1;
    }

    //update ships current location
    if (setLocation(pstShip, "Ithaca") < 0) {
        printE("Error: out of memory.\n");
        closeSocket(&nFd);
        return -1;
    }

    pstShip->nIthacaFd = nFd;
    saveState(pstShip);
    printF("Connected to Ithaca.\n");
    return 0;
}

/***********************************************
 * @Name: cmdListVoyages
 * @Def: LIST VOYAGES. Requests the available voyages and prints one line per
 *       frame received (Index&Total&ID&Object&Destination&Reward), reading
 *       exactly Total frames. Not allowed while a voyage is active.
 * @Arg: In: pstShip ship state (must be connected to Ithaca)
 *       In: nArgc, ppsArgv unused
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdListVoyages(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;

    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];
    int nIndex, nTotal;

    if (pstShip->nIthacaFd < 0) {
        printF("Error: not connected to Ithaca.\n");
        return -1;
    }

    if (pstShip->nHasVoyage) {
        printF("Error: you already have an active voyage.\n");
        return -1;
    }

    //request voyages from ithaca
    if (sendFrame(pstShip->nIthacaFd, TYPE_LIST_VOYAGES, FLAG_REQUEST, NULL, 0) != 0) {
        printF("Error: connection to Ithaca lost.\n");
        closeSocket(&pstShip->nIthacaFd);
        return -1;
    }

    //loop to get all the voyages (one per frame)
    nIndex = 0;
    nTotal = 1;
    while (nIndex < nTotal) {
        if (recvFrame(pstShip->nIthacaFd, &stFrame) != 1) {
            printF("Error: connection to Ithaca lost.\n");
            closeSocket(&pstShip->nIthacaFd);
            return -1;
        }
        frameDataToString(&stFrame, sData, sizeof(sData));

        if (stFrame.ucFlags != FLAGS_OK) {  // error: data is the reason
            sayError(sData);
            return -1;
        }

        //split index&total&id&object&destination&reward
        char *psIndex = strtok(sData, "&");
        char *psTotal = strtok(NULL, "&");

        if (psTotal == NULL) {  //ithaca has no voyages
            printF("No voyages available.\n");
            return 0;
        }
        char *psId = strtok(NULL, "&");
        char *psObject = strtok(NULL, "&");
        char *psDest = strtok(NULL, "&");
        char *psReward = strtok(NULL, "&");

        if (!psIndex || !psId || !psObject || !psDest || !psReward) {
            printF("Error: malformed reply from Ithaca.\n");
            return -1;
        }

        //update loop counters
        nIndex = atoi(psIndex);
        nTotal = atoi(psTotal);

        if (nIndex <= 0 || nTotal <= 0) {
            printF("Error: malformed reply from Ithaca.\n");
            return -1;
        }
        if (nIndex == 1) {
            printF("--- AVAILABLE VOYAGES ---\n");
        }

        char *psLine = NULL;
        if (asprintf(&psLine, "%2s. %-22s -> %-10s [%s]\n", psId, psObject, psDest, psReward) < 0) {
            psLine = NULL;
        }
        printAndFree(psLine);
    }
    return 0;
}

/***********************************************
 * @Name: cmdAcceptVoyage
 * @Def: ACCEPT <id>. Asks Ithaca for the voyage and, on success, stores it
 *       as the ship's active voyage and receives its object (OBJECT
 *       transfer) into the ship's folder. Without the object the voyage is
 *       dropped, as Ithaca also releases it. Not allowed while a voyage is
 *       active.
 * @Arg: In/Out: pstShip ship state (must be connected to Ithaca)
 *       In: nArgc unused
 *       In: ppsArgv ppsArgv[0] = voyage identifier
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdAcceptVoyage(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;

    tFrame stReply;
    char sData[FRAME_DATA_SIZE + 1];
    char *psPath = NULL;
    int nRes;

    if (pstShip->nIthacaFd < 0) {
        printF("Error: not connected to Ithaca.\n");
        return -1;
    }

    if (pstShip->nHasVoyage) {
        printF("Error: you already have an active voyage.\n");
        return -1;
    }

    if (sendFrame(pstShip->nIthacaFd, TYPE_ACCEPT, FLAG_REQUEST, ppsArgv[0], (int)strlen(ppsArgv[0])) != 0
        || recvFrame(pstShip->nIthacaFd, &stReply) != 1) {
        printF("Error: connection to Ithaca lost.\n");
        closeSocket(&pstShip->nIthacaFd);
        return -1;
    }
    frameDataToString(&stReply, sData, sizeof(sData));

    if (stReply.ucFlags != FLAGS_OK) {
        sayError(sData);
        return -1;
    }

    //split OK&<VoyageID>&<Object>&<Destination>&<Reward>
    char *psOk = strtok(sData, "&");
    char *psId = strtok(NULL, "&");
    char *psObject = strtok(NULL, "&");
    char *psDest = strtok(NULL, "&");
    char *psReward = strtok(NULL, "&");

    if (!psOk || !psId || !psObject || !psDest || !psReward) {
        printF("Error: malformed reply from Ithaca.\n");
        return -1;
    }

    //update odysseus current voyage
    if (setVoyage(pstShip, atoi(psId), psObject, psDest, atoi(psReward)) < 0) {
        printE("Error: out of memory.\n");
        return -1;
    }

    char *psMsg = NULL;
    if (asprintf(&psMsg, "Voyage %d accepted.\nDestination: %s.\n\nReceiving %s...\n",
                 pstShip->stVoyage.nId, pstShip->stVoyage.psDestination, pstShip->stVoyage.psObject) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);

    //ithaca sends the object after the OK
    nRes = receiveFile(pstShip->nIthacaFd, "OBJECT", pstShip->stConfig.psFilePath, &psPath, pstShip->pnStop);
    if (nRes != TRANSFER_OK) {
        if (nRes == TRANSFER_LOST) {
            reportLost(pstShip, "Ithaca");
            closeSocket(&pstShip->nIthacaFd);
        } else {
            printF("Error: the object could not be received. The voyage has been cancelled.\n");
        }
        clearVoyage(pstShip);
        return -1;
    }

    //object is saved to ship
    pstShip->stVoyage.psObjectPath = psPath;
    saveState(pstShip);
    printF("Object transferred correctly.\n");
    return 0;
}

// ------- sailing ---------

/***********************************************
 * @Name: findKnownIsland
 * @Def: Looks up an island the ship knows (Aeaea or one learned from a map).
 *       The comparison is case-insensitive.
 * @Arg: In: pstShip ship state
 *       In: psName island name
 * @Ret: Pointer to the island, or NULL if unknown.
 ***********************************************/
const tKnownIsland *findKnownIsland(const tShip *pstShip, const char *psName) {
    for (int i = 0; i < pstShip->nNumIslands; i++) {
        if (strcasecmp(pstShip->pstIslands[i].sName, psName) == 0) {
            return &pstShip->pstIslands[i];
        }
    }
    return NULL;
}

/***********************************************
 * @Name: isDirectRoute
 * @Def: Checks whether a known route connects two islands. Routes are
 *       bidirectional, so both orders are checked.
 * @Arg: In: pstShip ship state
 *       In: psFrom, psTo the two islands
 * @Ret: 1 if a direct route is known, 0 otherwise.
 ***********************************************/
int isDirectRoute(const tShip *pstShip, const char *psFrom, const char *psTo) {
    for (int i = 0; i < pstShip->nNumRoutes; i++) {
        const tKnownRoute *pstR = &pstShip->pstRoutes[i];
        if ((strcasecmp(pstR->sA, psFrom) == 0 && strcasecmp(pstR->sB, psTo) == 0) ||
            (strcasecmp(pstR->sA, psTo) == 0 && strcasecmp(pstR->sB, psFrom) == 0)) {
            return 1;
        }
    }
    return 0;
}

/***********************************************
 * @Name: totalProvisions
 * @Def: Adds up the kilograms of every product in the cargo.
 * @Arg: In: pstShip ship state
 * @Ret: Total provisions in kilograms.
 ***********************************************/
int totalProvisions(const tShip *pstShip) {
    int nTotal = 0;
    for (int i = 0; i < pstShip->stConfig.nNumFoodItems; i++) {
        nTotal += pstShip->stConfig.pstFoodSupplies[i].nQuantity;
    }
    return nTotal;
}

/***********************************************
 * @Name: consumeProvisions
 * @Def: Removes kilograms of food from the cargo, emptying products in cargo
 *       order until the amount is covered or the cargo is empty.
 * @Arg: In/Out: pstShip ship state
 *       In: nKg kilograms to consume
 * @Ret: None.
 ***********************************************/
void consumeProvisions(tShip *pstShip, int nKg) {
    for (int i = 0; i < pstShip->stConfig.nNumFoodItems && nKg > 0; i++) {
        tFood *pstFood = &pstShip->stConfig.pstFoodSupplies[i];

        if (pstFood->nQuantity < nKg) {     //not enough of this item
            nKg -= pstFood->nQuantity;
            pstFood->nQuantity = 0;
        } else {
            pstFood->nQuantity -= nKg;
            nKg = 0;
        }
    }
}

/***********************************************
 * @Name: nowMs
 * @Def: Current time of a monotonic clock, used to time the rations.
 *       Monotonic means it never jumps if the system clock is changed.
 * @Ret: Milliseconds since an arbitrary fixed point.
 ***********************************************/
long nowMs(void) {
    struct timespec stTs;
    clock_gettime(CLOCK_MONOTONIC, &stTs);
    return stTs.tv_sec * 1000L + stTs.tv_nsec / 1000000L;
}

/***********************************************
 * @Name: waitForDocking
 * @Def: Waits offshore after the island answered WAIT. poll() sleeps until
 *       either the island sends DOCKED or the next ration is due, so no
 *       CPU is used while waiting. Every full 5 seconds the crew eats 7 kg,
 *       if provisions reach 0 the ship is lost at sea.
 * @Arg: In/Out: pstShip ship state (connected to the island)
 *       In: psIsland island name, for the messages
 * @Ret: 1 if the ship docked, 0 otherwise (lost at sea, connection lost or
 *       interrupted). In every 0 case the island socket is closed.
 ***********************************************/
int waitForDocking(tShip *pstShip, const char *psIsland) {
    struct pollfd astFds[2];
    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];
    char *psMsg = NULL;
    char *psLine = NULL;
    char *apsTokens[MAX_ARGS];
    int nTokens;

    long nNextRation = nowMs() + RATION_INTERVAL_MS;

    //poll watches the island socket and the keyboard
    astFds[0].fd = pstShip->nIslandFd;
    astFds[0].events = POLLIN;
    astFds[1].fd = STDIN_FILENO;
    astFds[1].events = POLLIN;

    pstShip->nWaiting = 1;
    printF("\n$ ");

    while (1) {
        long nRemaining = nNextRation - nowMs();
        if (nRemaining < 0) {
            nRemaining = 0;
        }

        astFds[0].revents = 0;
        astFds[1].revents = 0;
        int nRet = poll(astFds, 2, (int)nRemaining);

        //ctrl+c (EINTR) or error
        if (nRet < 0) {
            pstShip->nWaiting = 0;
            pstShip->nShouldExit = 1;
            closeSocket(&pstShip->nIslandFd);
            return 0;
        }

        //message from the island
        if (astFds[0].revents != 0) {
            if (recvFrame(pstShip->nIslandFd, &stFrame) != 1) {
                pstShip->nWaiting = 0;
                printF("Error: connection to the island lost.\n");
                closeSocket(&pstShip->nIslandFd);
                return 0;
            }
            frameDataToString(&stFrame, sData, sizeof(sData));

            //ok frame with "DOCKED" allows access
            if (stFrame.ucType == TYPE_ISLAND_ARRIVE && stFrame.ucFlags == FLAGS_OK && strcmp(sData, "DOCKED") == 0) {
                pstShip->nWaiting = 0;
                if (asprintf(&psMsg, "\n>>> %s has granted access to the port.\n", psIsland) < 0) {
                    psMsg = NULL;
                }
                printAndFree(psMsg);
                return 1;
            }
        }

        //command typed while waiting
        if (astFds[1].revents != 0) {
            psLine = readDynamic(STDIN_FILENO, 1);
            if (psLine == NULL) {           //stdin closed
                pstShip->nWaiting = 0;
                pstShip->nShouldExit = 1;
                closeSocket(&pstShip->nIslandFd);
                return 0;
            }
            nTokens = tokenizeLine(psLine, apsTokens, MAX_ARGS);
            processLine(pstShip, apsTokens, nTokens);
            free(psLine);
            printF("\n$ ");
        }

        //not time to eat yet
        if (nowMs() < nNextRation) {
            continue;
        }

        consumeProvisions(pstShip, RATION_KG);
        nNextRation += RATION_INTERVAL_MS;
        saveState(pstShip);

        psMsg = NULL;
        if (asprintf(&psMsg, "\n>>> The crew consumes another ration.\nProvisions remaining: %d kg\n", totalProvisions(pstShip)) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);

        //ship ran out of provisions
        if (totalProvisions(pstShip) <= 0) {
            psMsg = NULL;
            if (asprintf(&psMsg, "\nThe crew has run out of provisions.\nOdysseus %s has been lost at sea.\n", pstShip->stConfig.psName) < 0) {
                psMsg = NULL;
            }
            printAndFree(psMsg);
            pstShip->nWaiting = 0;
            closeSocket(&pstShip->nIslandFd);

            //voyage and the object are lost
            deleteShipState(pstShip);
            pstShip->nShouldExit = 1;
            return 0;
        }
        printF("\n$ ");     //prompt back after the ration message
    }
}

/***********************************************
 * @Name: sailToIthaca
 * @Def: SAIL Ithaca from an island. Leaves the island's port and sails
 *       home. Ithaca has no market, so the ship arrives unconnected and
 *       uses CONNECT ITHACA to enter its port.
 * @Arg: In/Out: pstShip ship state
 * @Ret: 0 if the ship arrived, -1 otherwise (message already printed).
 ***********************************************/
int sailToIthaca(tShip *pstShip) {
    char *psMsg = NULL;

    if (strcasecmp(pstShip->psLocation, "Ithaca") == 0) {
        printF("We are already in Ithaca.\n");
        return -1;
    }

    if (asprintf(&psMsg, "Leaving %s...\nSailing to Ithaca...\n", pstShip->psLocation) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
    leaveCurrentPort(pstShip);

    if (setLocation(pstShip, "Ithaca") < 0) {
        printF("Error: out of memory.\n");
        return -1;
    }
    saveState(pstShip);
    printF("\nWe have reached the shores of Ithaca.\nUse CONNECT ITHACA to enter the port.\n");
    return 0;
}

/***********************************************
 * @Name: cmdSail
 * @Def: SAIL <island>. From Ithaca only the starting island from the config is
 *       valid; from an island, only a known direct route. Leaves the current
 *       port, connects to the destination and announces the arrival. If the
 *       port is full, waits offshore (see waitForDocking).
 * @Arg: In/Out: pstShip ship state
 *       In: nArgc unused
 *       In: ppsArgv ppsArgv[0] = destination island
 * @Ret: 0 if the ship docked, -1 otherwise (message already printed).
 ***********************************************/
int cmdSail(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;

    tFrame stReply;
    char sData[FRAME_DATA_SIZE + 1];
    char *psMsg = NULL;
    int nFd;

    if (pstShip->psLocation == NULL || pstShip->psLocation[0] == '\0') {
        printF("Error: you are not at any port.\n");
        return -1;
    }

    //can always go back to ithaca
    if (strcasecmp(ppsArgv[0], "Ithaca") == 0) {
        return sailToIthaca(pstShip);
    }

    int nFromIthaca = (strcasecmp(pstShip->psLocation, "Ithaca") == 0);
    const tKnownIsland *pstDest = findKnownIsland(pstShip, ppsArgv[0]);
    int nRejoin = 0;

    int nReachable = 0;
    if (pstDest != NULL) {
        //ship has no connection to ithaca or islands, already at the destination (restored from a previous execution, or after a failed SAIL)
        nRejoin = (pstShip->nIslandFd < 0 && pstShip->nIthacaFd < 0 && strcasecmp(pstShip->psLocation, pstDest->sName) == 0);
        if (nRejoin) {  
            nReachable = 1;
        } else if (nFromIthaca) {   //from ithaca only initial island valid (from dat)
            nReachable = (strcasecmp(pstDest->sName, pstShip->stConfig.psIslandName) == 0);
        } else {    //only direct routes allowed
            nReachable = isDirectRoute(pstShip, pstShip->psLocation, pstDest->sName);
        }
    }

    if (!nReachable) {
        if (asprintf(&psMsg, "We can't sail to %s from here...\n", ppsArgv[0]) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
        return -1;
    }

    if (nRejoin) {
        if (asprintf(&psMsg, "Returning to the port of %s...\n", pstDest->sName) < 0) {
            psMsg = NULL;
        }
    } else if (asprintf(&psMsg, "Leaving %s...\nSailing to %s...\n", pstShip->psLocation, pstDest->sName) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
    leaveCurrentPort(pstShip);

    //connect to new island
    nFd = connectToServer(pstDest->sIp, pstDest->nPort);
    if (nFd < 0) {
        psMsg = NULL;
        if (asprintf(&psMsg, "Error: cannot reach %s.\n", pstDest->sName) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
        //at sea, psLocation still holds the last port
        return -1;
    }

    //arrive at insland
    if (sendTextFrame(nFd, TYPE_ISLAND_ARRIVE, FLAG_REQUEST, pstShip->stConfig.psName) != 0
        || recvFrame(nFd, &stReply) != 1) {
        printF("Error: the island did not answer.\n");
        closeSocket(&nFd);
        return -1;
    }
    frameDataToString(&stReply, sData, sizeof(sData));
    if (stReply.ucFlags != FLAGS_OK) {
        sayError(sData);
        closeSocket(&nFd);
        return -1;
    }

    pstShip->nIslandFd = nFd;

    psMsg = NULL;
    if (asprintf(&psMsg, "\nConnected to %s.\n", pstDest->sName) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);

    if (strcmp(sData, "WAIT") == 0) {   //port is full
        psMsg = NULL;
        if (asprintf(&psMsg, "Waiting off the coast of %s...\n", pstDest->sName) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
        printF("The harbor is full. We drop anchor and wait.\n");
        if (!waitForDocking(pstShip, pstDest->sName)) {
            return -1;
        }
    } else {
        psMsg = NULL;
        if (asprintf(&psMsg, "%s has granted access to the port.\n", pstDest->sName) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
    }

    if (setLocation(pstShip, pstDest->sName) < 0) {
        printF("Error: out of memory.\n");
        return -1;
    }
    saveState(pstShip);

    //arrived where the object has to be delivered
    if (pstShip->nHasVoyage && !pstShip->stVoyage.nDelivered && strcasecmp(pstDest->sName, pstShip->stVoyage.psDestination) == 0) {
        psMsg = NULL;
        if (asprintf(&psMsg, "\n>>> We have reached %s, the destination of our voyage.\nUse DELIVER to hand over the %s.\n",
                     pstDest->sName, pstShip->stVoyage.psObject) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
    }
    return 0;
}

//SHOP ACTIONS

/***********************************************
 * @Name: cmdListMarket
 * @Def: LIST MARKET. Requests the island's market and prints one line per
 *       product plus the final map entry, reading exactly Total frames.
 * @Arg: In: pstShip ship state (must be docked)
 *       In: nArgc, ppsArgv unused
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdListMarket(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;

    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];

    if (pstShip->nIslandFd < 0 || pstShip->psLocation == NULL) {
        printF("Error: you are not docked at any island.\n");
        return -1;
    }

    //request market from insland
    if (sendFrame(pstShip->nIslandFd, TYPE_LIST_MARKET, FLAG_REQUEST, NULL, 0) != 0) {
        printF("Error: connection to the island lost.\n");
        closeSocket(&pstShip->nIslandFd);
        return -1;
    }

    int nIndex = 0;
    int nTotal = 1;
    while (nIndex < nTotal) {
        if (recvFrame(pstShip->nIslandFd, &stFrame) != 1) {
            printF("Error: connection to the island lost.\n");
            closeSocket(&pstShip->nIslandFd);
            return -1;
        }
        frameDataToString(&stFrame, sData, sizeof(sData));

        if (stFrame.ucFlags != FLAGS_OK) {
            sayError(sData);
            return -1;
        }

        //split index&total&name&amount&price
        char *psIndex = strtok(sData, "&");
        char *psTotal = strtok(NULL, "&");
        char *psName = strtok(NULL, "&");
        char *psAmount = strtok(NULL, "&");
        char *psPrice = strtok(NULL, "&");
        if (!psIndex || !psTotal || !psName || !psAmount || !psPrice) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        //update loop counters
        nIndex = atoi(psIndex);
        nTotal = atoi(psTotal);
        if (nIndex <= 0 || nTotal <= 0) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        char *psLine = NULL;

        //print header on first interation
        if (nIndex == 1) {
            char *psUpper = dupString(pstShip->psLocation);
            if (psUpper != NULL) {
                for (int i = 0; psUpper[i] != '\0'; i++) {
                    psUpper[i] = (char)toupper((unsigned char)psUpper[i]);
                }
            }
            psLine = NULL;
            if (asprintf(&psLine, "--- %s MARKET ---\n", psUpper ? psUpper : pstShip->psLocation) < 0) {
                psLine = NULL;
            }
            free(psUpper);
            printAndFree(psLine);
        }
        psLine = NULL;

        if (strcmp(psName, "MAP") == 0) {
            if (asprintf(&psLine, "%-32s%s gold\n", "Map", psPrice) < 0) {
                psLine = NULL;
            }
        } else {
            if (asprintf(&psLine, "%-22s%4s kg %4s gold/kg\n", psName, psAmount, psPrice) < 0) {
                psLine = NULL;
            }
        }
        printAndFree(psLine);
    }
    return 0;
}

//TRADING HELPERS

/***********************************************
 * @Name: isDocked
 * @Def: Checks whether the ship is connected to an island (not Ithaca).
 * @Arg: In: pstShip ship state
 * @Ret: 1 if docked at an island, 0 otherwise.
 ***********************************************/
int isDocked(const tShip *pstShip) {
    return pstShip->nIslandFd >= 0 && pstShip->psLocation != NULL && strcasecmp(pstShip->psLocation, "Ithaca") != 0;
}

/***********************************************
 * @Name: islandLost
 * @Def: Reports a lost island connection and closes the socket.
 * @Arg: In/Out: pstShip ship state
 * @Ret: Always -1, so callers can write "return islandLost(pstShip);".
 ***********************************************/
int islandLost(tShip *pstShip) {
    reportLost(pstShip, "the island");
    closeSocket(&pstShip->nIslandFd);
    return -1;
}

/***********************************************
 * @Name: findCargo
 * @Def: Looks up a product in the cargo (case-insensitive).
 * @Arg: In: pstShip ship state
 *       In: psName product name
 * @Ret: Index of the product in the cargo, or -1 if not carried.
 ***********************************************/
int findCargo(const tShip *pstShip, const char *psName) {
    for (int i = 0; i < pstShip->stConfig.nNumFoodItems; i++) {
        if (strcasecmp(pstShip->stConfig.pstFoodSupplies[i].psProduct, psName) == 0) {
            return i;
        }
    }
    return -1;
}

/***********************************************
 * @Name: addCargo
 * @Def: Adds kilograms of a product to the cargo, creating a new entry if
 *       the ship does not carry it yet.
 * @Arg: In/Out: pstShip ship state
 *       In: psName product name
 *       In: nKg kilograms to add
 * @Ret: 0 on success, -1 if memory could not be allocated.
 ***********************************************/
int addCargo(tShip *pstShip, const char *psName, int nKg) {
    int nIdx = findCargo(pstShip, psName);
    tFood *pstNew;
    char *psCopy;

    if (nIdx >= 0) {    //cargo already exists
        pstShip->stConfig.pstFoodSupplies[nIdx].nQuantity += nKg;
        return 0;
    }
    psCopy = dupString(psName);
    if (psCopy == NULL) {
        return -1;
    }

    //allocing memory for new cargo
    pstNew = realloc(pstShip->stConfig.pstFoodSupplies, sizeof(tFood) * (pstShip->stConfig.nNumFoodItems + 1));
    if (pstNew == NULL) {
        free(psCopy);
        return -1;
    }
    pstShip->stConfig.pstFoodSupplies = pstNew;
    pstNew[pstShip->stConfig.nNumFoodItems].psProduct = psCopy;
    pstNew[pstShip->stConfig.nNumFoodItems].nQuantity = nKg;
    pstShip->stConfig.nNumFoodItems++;
    return 0;
}

/***********************************************
 * @Name: queryPrice
 * @Def: Silent LIST MARKET used before buying: reads the whole market
 *       (every frame, so none is left in the socket) and keeps the price of
 *       one product. Lets the ship check it can afford a purchase before
 *       asking the island, which knows nothing about the ship's gold.
 * @Arg: In/Out: pstShip ship state (must be docked)
 *       In: psProduct product to look for
 *       Out: pnPrice price per kilogram, if found
 * @Ret: 1 if found, 0 if the island does not sell it, -1 on error.
 ***********************************************/
int queryPrice(tShip *pstShip, const char *psProduct, int *pnPrice) {
    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];
    int nIndex = 0;
    int nTotal = 1;
    int nFound = 0;

    if (sendFrame(pstShip->nIslandFd, TYPE_LIST_MARKET, FLAG_REQUEST, NULL, 0) != 0) {
        return islandLost(pstShip);
    }

    while (nIndex < nTotal) { //read all frames
        if (recvFrame(pstShip->nIslandFd, &stFrame) != 1) {
            return islandLost(pstShip);
        }

        frameDataToString(&stFrame, sData, sizeof(sData));
        if (stFrame.ucFlags != FLAGS_OK) {
            sayError(sData);
            return -1;
        }

        char *psIndex = strtok(sData, "&");
        char *psTotal = strtok(NULL, "&");
        char *psName = strtok(NULL, "&");
        char *psAmount = strtok(NULL, "&");
        char *psPrice = strtok(NULL, "&");
        if (!psIndex || !psTotal || !psName || !psAmount || !psPrice) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        nIndex = atoi(psIndex);
        nTotal = atoi(psTotal);
        if (nIndex <= 0 || nTotal <= 0) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        if (strcmp(psName, "MAP") != 0 && strcasecmp(psName, psProduct) == 0) {
            *pnPrice = atoi(psPrice);
            nFound = 1;
        }
    }
    return nFound;
}

/***********************************************
 * @Name: tradeRequest
 * @Def: Sends a BUY or SELL request ("<product>&<amount>") and reads the reply.
 * @Arg: In/Out: pstShip ship state (must be docked)
 *       In: ucType TYPE_BUY or TYPE_SELL
 *       In: psProduct product name
 *       In: nAmount kilograms
 *       Out: pstReply reply frame from the island
 * @Ret: 0 if a reply was received, -1 on error (message already printed).
 ***********************************************/
int tradeRequest(tShip *pstShip, unsigned char ucType, const char *psProduct, int nAmount, tFrame *pstReply) {
    char *psData = NULL;
    int nLen = asprintf(&psData, "%s&%d", psProduct, nAmount);
    int nRet;

    if (nLen < 0) {
        printE("Error: out of memory.\n");
        return -1;
    }

    //send buy/sell request
    nRet = sendFrame(pstShip->nIslandFd, ucType, FLAG_REQUEST, psData, nLen);
    free(psData);

    //get answer
    if (nRet != 0 || recvFrame(pstShip->nIslandFd, pstReply) != 1) {
        return islandLost(pstShip);
    }
    return 0;
}

/***********************************************
 * @Name: parseTradeReply
 * @Def: Splits a successful trade reply "OK&<Product>&<Amount>&<Money>".
 *       The pointers returned point into psData, which is modified.
 * @Arg: In/Out: psData reply data, modified in place
 *       Out: ppsProduct product name, as written by the island
 *       Out: pnAmount kilograms traded
 *       Out: pnMoney cost (BUY) or income (SELL)
 * @Ret: 0 on success, -1 if the reply is malformed.
 ***********************************************/
int parseTradeReply(char *psData, char **ppsProduct, int *pnAmount, int *pnMoney) {
    char *psOk = strtok(psData, "&");
    char *psAmount;
    char *psMoney;

    *ppsProduct = strtok(NULL, "&");
    psAmount = strtok(NULL, "&");
    psMoney = strtok(NULL, "&");
    if (!psOk || !*ppsProduct || !psAmount || !psMoney) {
        return -1;
    }
    *pnAmount = atoi(psAmount);
    *pnMoney = atoi(psMoney);
    return 0;
}

// BUY AND SELL

/***********************************************
 * @Name: cmdBuy
 * @Def: BUY <product> <amount>. Checks the price first so the purchase is
 *       only requested if the ship can afford it, then buys and adds the
 *       food to the cargo.
 * @Arg: In/Out: pstShip ship state (must be docked)
 *       In: nArgc unused
 *       In: ppsArgv [0] = product, [1] = amount in kilograms
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdBuy(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;

    tFrame stReply;
    char sData[FRAME_DATA_SIZE + 1];
    char *psProduct = NULL;
    char *psMsg = NULL;
    int nAmount = atoi(ppsArgv[1]);
    int nPrice = 0;
    int nBoughtKg = 0;
    int nCost = 0;
    int nRes;

    if (!isDocked(pstShip)) {
        printF("Error: you are not docked at any island.\n");
        return -1;
    }
    if (nAmount <= 0) {
        printF("Error: the amount must be positive.\n");
        return -1;
    }

    nRes = queryPrice(pstShip, ppsArgv[0], &nPrice);
    if (nRes < 0) {
        return -1;
    }
    if (nRes == 0) {
        sayError("the island does not sell that product");
        return -1;
    }
    if (nAmount > pstShip->nMoney / nPrice) { //check if enough gold
        printF("Error: not enough gold.\n");
        return -1;
    }

    //send and receive trade frame
    if (tradeRequest(pstShip, TYPE_BUY, ppsArgv[0], nAmount, &stReply) < 0) {
        return -1;
    }
    frameDataToString(&stReply, sData, sizeof(sData));
    if (stReply.ucFlags != FLAGS_OK) {
        sayError(sData);
        return -1;
    }

    if (parseTradeReply(sData, &psProduct, &nBoughtKg, &nCost) < 0) {
        printF("Error: malformed reply from the island.\n");
        return -1;
    }

    if (addCargo(pstShip, psProduct, nBoughtKg) < 0) {  //add cargo to ship
        printE("Error: out of memory.\n");
        return -1;
    }
    pstShip->nMoney -= nCost;   //only take gold after cargo was succesfully added

    saveState(pstShip);
    if (asprintf(&psMsg, "Bought %d kg of %s for %d gold.\n", nBoughtKg, psProduct, nCost) < 0) {
        psMsg = NULL;
    }

    printAndFree(psMsg);
    return 0;
}

/***********************************************
 * @Name: cmdSell
 * @Def: SELL <product> <amount>. Checks the cargo holds enough of the
 *       product, sells it and adds the income to the ship's gold.
 * @Arg: In/Out: pstShip ship state (must be docked)
 *       In: nArgc unused
 *       In: ppsArgv [0] = product, [1] = amount in kilograms
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdSell(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;

    tFrame stReply;
    char sData[FRAME_DATA_SIZE + 1];
    char *psProduct = NULL;
    char *psMsg = NULL;
    int nAmount = atoi(ppsArgv[1]);
    int nSoldKg = 0;
    int nIncome = 0;
    int nIdx;

    if (!isDocked(pstShip)) {
        printF("Error: you are not docked at any island.\n");
        return -1;
    }
    if (nAmount <= 0) {
        printF("Error: the amount must be positive.\n");
        return -1;
    }

    nIdx = findCargo(pstShip, ppsArgv[0]);
    if (nIdx < 0) {
        sayError("you do not carry that product");
        return -1;
    }
    if (pstShip->stConfig.pstFoodSupplies[nIdx].nQuantity < nAmount) {
        sayError("not enough of that product in the cargo");
        return -1;
    }

    if (tradeRequest(pstShip, TYPE_SELL, ppsArgv[0], nAmount, &stReply) < 0) {
        return -1;
    }
    frameDataToString(&stReply, sData, sizeof(sData));
    if (stReply.ucFlags != FLAGS_OK) {
        sayError(sData);
        return -1;
    }
    if (parseTradeReply(sData, &psProduct, &nSoldKg, &nIncome) < 0) {
        printF("Error: malformed reply from the island.\n");
        return -1;
    }

    pstShip->stConfig.pstFoodSupplies[nIdx].nQuantity -= nSoldKg;
    pstShip->nMoney += nIncome;
    saveState(pstShip);
    if (asprintf(&psMsg, "Sold %d kg of %s for %d gold.\n", nSoldKg, psProduct, nIncome) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
    return 0;
}

/***********************************************
 * @Name: addKnownIsland
 * @Def: Adds an island learned from a map, unless it is already known.
 * @Arg: In/Out: pstShip ship state
 *       In: psName, psIp, nPort island name and address
 * @Ret: 0 on success or if already known, -1 if memory could not be allocated.
 ***********************************************/
int addKnownIsland(tShip *pstShip, const char *psName, const char *psIp, int nPort) {
    //check if island already known
    if (findKnownIsland(pstShip, psName) != NULL) {
        return 0;
    }

    tKnownIsland *pstNew = realloc(pstShip->pstIslands, sizeof(tKnownIsland) * (pstShip->nNumIslands + 1));
    if (pstNew == NULL) {
        return -1;
    }
    pstShip->pstIslands = pstNew;

    tKnownIsland *pstIsland = &pstShip->pstIslands[pstShip->nNumIslands];
    pstIsland->sName = dupString(psName);
    pstIsland->sIp = dupString(psIp);
    pstIsland->nPort = nPort;
    if (pstIsland->sName == NULL || pstIsland->sIp == NULL) {
        free(pstIsland->sName);
        free(pstIsland->sIp);
        return -1;
    }

    pstShip->nNumIslands++;
    return 0;
}

/***********************************************
 * @Name: addKnownRoute
 * @Def: Adds a bidirectional route between two islands, unless already known.
 * @Arg: In/Out: pstShip ship state
 *       In: psA, psB the two islands
 * @Ret: 1 if the route is new, 0 if already known, -1 on memory error.
 ***********************************************/
int addKnownRoute(tShip *pstShip, const char *psA, const char *psB) {
    //check if route is already known
    if (isDirectRoute(pstShip, psA, psB)) {
        return 0;
    }

    tKnownRoute *pstNew = realloc(pstShip->pstRoutes, sizeof(tKnownRoute) * (pstShip->nNumRoutes + 1));
    if (pstNew == NULL) {
        return -1;
    }
    pstShip->pstRoutes = pstNew;

    tKnownRoute *pstRoute = &pstShip->pstRoutes[pstShip->nNumRoutes];
    pstRoute->sA = dupString(psA);
    pstRoute->sB = dupString(psB);
    if (pstRoute->sA == NULL || pstRoute->sB == NULL) {
        free(pstRoute->sA);
        free(pstRoute->sB);
        return -1;
    }

    pstShip->nNumRoutes++;
    return 1;
}

/***********************************************
 * @Name: cmdBuyMap
 * @Def: BUY MAP 1. Buys the local map of the docked island (50 gold) and
 *       adds every route it contains, with the neighbours' addresses, to
 *       the ship's known map. Buying the same map again costs gold again
 *       but adds nothing new.
 * @Arg: In/Out: pstShip ship state (must be docked)
 *       In: nArgc number of arguments
 *       In: ppsArgv ppsArgv[0] = amount (only 1 is valid)
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdBuyMap(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];
    int nIndex = 0, nTotal = 1, nCharged = 0, nRoutes = 0;

    if (nArgc != 1 || atoi(ppsArgv[0]) != 1) {
        printF("Error: only one map can be bought at a time (BUY MAP 1).\n");
        return -1;
    }
    if (pstShip->nIslandFd < 0) {
        printF("Error: you are not docked at an island.\n");
        return -1;
    }
    if (pstShip->nMoney < MAP_PRICE) {
        printF("Error: not enough gold.\n");
        return -1;
    }

    if (sendFrame(pstShip->nIslandFd, TYPE_BUY_MAP, FLAG_REQUEST, "1", 1) != 0) {
        printF("Error: connection to the island lost.\n");
        closeSocket(&pstShip->nIslandFd);
        return -1;
    }

    //receive one frame per route
    while (nIndex < nTotal) {
        if (recvFrame(pstShip->nIslandFd, &stFrame) != 1) {
            printF("Error: connection to the island lost.\n");
            closeSocket(&pstShip->nIslandFd);
            return -1;
        }
        frameDataToString(&stFrame, sData, sizeof(sData));
        if (stFrame.ucFlags != FLAGS_OK) {
            sayError(sData);
            return -1;
        }

        //split OK&50&Index&Total&Name&IP&Port   (or OK&50&0 when there are no routes)
        char *psOk = strtok(sData, "&");
        char *psPrice = strtok(NULL, "&");
        char *psIndex = strtok(NULL, "&");
        char *psTotal = strtok(NULL, "&");
        if (!psOk || !psPrice || !psIndex) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        //charge ship (only once)
        if (!nCharged) {
            pstShip->nMoney -= atoi(psPrice);
            nCharged = 1;
        }

        //map has no routes
        if (psTotal == NULL) {  
            break;
        }

        char *psName = strtok(NULL, "&");
        char *psIp = strtok(NULL, "&");
        char *psPort = strtok(NULL, "&");
        if (!psName || !psIp || !psPort) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        nIndex = atoi(psIndex);
        nTotal = atoi(psTotal);
        if (nIndex <= 0 || nTotal <= 0) {
            printF("Error: malformed reply from the island.\n");
            return -1;
        }

        if (addKnownIsland(pstShip, psName, psIp, atoi(psPort)) < 0) {
            printE("Error: out of memory.\n");
            return -1;
        }

        int nAdded = addKnownRoute(pstShip, pstShip->psLocation, psName);
        if (nAdded < 0) {
            printE("Error: out of memory.\n");
            return -1;
        }
        nRoutes += nAdded; 
    }

    saveState(pstShip);
    char *psMsg = NULL;
    if (asprintf(&psMsg, "Bought the map of %s for %d gold.\n%s", pstShip->psLocation, MAP_PRICE, nRoutes > 0 ? "New routes have been charted.\n" : "") < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
    return 0;
}

/***********************************************
 * @Name: cmdMap
 * @Def: MAP. Local command (no frames). Converts the ship's known islands
 *       and routes into the array SPHRAGIS expects, with every route listed
 *       for both of its islands, and lets SPHRAGIS draw it.
 * @Arg: In: pstShip ship state
 *       In: nArgc, ppsArgv unused
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdMap(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;

    int nCount = pstShip->nNumIslands;
    int nOk = 1;

    //one SPHRAGIS entry per known island
    SPHRAGIS_Island *pstMap = malloc(nCount * sizeof(SPHRAGIS_Island));
    if (pstMap == NULL) {
        printE("Error: out of memory.\n");
        return -1;
    }
    memset(pstMap, 0, nCount * sizeof(SPHRAGIS_Island));

    //build one SPHRAGIS entry per island
    for (int i = 0; i < nCount && nOk; i++) {
        char *psName = pstShip->pstIslands[i].sName;
        int nNeighbours = 0;

        //count island's neighbours, to knowhow big the array of names must be (can be origin or destination)
        for (int r = 0; r < pstShip->nNumRoutes; r++) {
            if (strcasecmp(pstShip->pstRoutes[r].sA, psName) == 0 || strcasecmp(pstShip->pstRoutes[r].sB, psName) == 0) {
                nNeighbours++;
            }
        }

        pstMap[i].name = psName;
        pstMap[i].known_island_count = nNeighbours;
        if (nNeighbours == 0) {
            continue;
        }

        //Array of pointers to the neighbour names
        pstMap[i].known_islands = malloc(sizeof(char *) * nNeighbours);
        if (pstMap[i].known_islands == NULL) {
            nOk = 0;
            break;
        }

        int k = 0;
        for (int r = 0; r < pstShip->nNumRoutes; r++) {
            if (strcasecmp(pstShip->pstRoutes[r].sA, psName) == 0) {    //island is origin, add destination
                pstMap[i].known_islands[k++] = pstShip->pstRoutes[r].sB;
            } else if (strcasecmp(pstShip->pstRoutes[r].sB, psName) == 0) {     //island is destination, add origin
                pstMap[i].known_islands[k++] = pstShip->pstRoutes[r].sA;
            }
        }
    }

    if (!nOk) {
        printE("Error: out of memory.\n");
    } else {
        //SPHRAGIS draws map
        int nRet = SPHRAGIS_display_map(pstMap, nCount);
        if (nRet == SPHRAGIS_ERROR) {
            printF("Error: the terminal needs at least 80 columns to draw the map.\n");
        } else if (nRet == SPHRAGIS_ERROR_INVALID_ISLAND) {
            printF("Error: the map contains an invalid or duplicated island.\n");
        } else if (nRet == SPHRAGIS_ERROR_INVALID_CONNECTION) {
            printF("Error: the map contains an invalid route.\n");
        }
        nOk = (nRet == SPHRAGIS_OK);
    }

    //free what was allocated: arrays of pointers and top-level array. 
    //name strings belong to the ship so no free here.
    for (int i = 0; i < nCount; i++) {
        free(pstMap[i].known_islands);
    }
    free(pstMap);
    return nOk ? 0 : -1;
}

/***********************************************
 * @Name: cmdStatus
 * @Def: STATUS. Local command (no frames). Prints gold, cargo, total
 *       provisions, active voyage and current location.
 * @Arg: In: pstShip ship state
 *       In: nArgc, ppsArgv unused
 * @Ret: Always 0.
 ***********************************************/
int cmdStatus(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;
    char *psMsg = NULL;
    int nTotal = 0;

    tOdysseus tOdysseus = pstShip->stConfig;

    //ship name in uppercase
    char *psUpper = dupString(tOdysseus.psName);
    if (psUpper != NULL) {
        for (int i = 0; psUpper[i] != '\0'; i++) {
            psUpper[i] = (char)toupper((unsigned char)psUpper[i]);
        }
    }

    if (asprintf(&psMsg, "--- %s ---\nGold: %d\n", psUpper ? psUpper : tOdysseus.psName, pstShip->nMoney) < 0) {
        psMsg = NULL;
    }
    free(psUpper);
    printAndFree(psMsg);


    printF("\nCargo:\n");
    for (int i = 0; i < tOdysseus.nNumFoodItems; i++) {
        tFood *pstFood = &tOdysseus.pstFoodSupplies[i];
        psMsg = NULL;
        if (asprintf(&psMsg, "%s: %d kg\n", pstFood->psProduct, pstFood->nQuantity) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
        nTotal += pstFood->nQuantity;
    } 

    psMsg = NULL;
    if (asprintf(&psMsg, "\nTotal provisions: %d kg\n\n", nTotal) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);

    tActiveVoyage tVoyage = pstShip->stVoyage;

    psMsg = NULL;
    if (pstShip->nHasVoyage) {
        //check if voyage item delivered or not
        const char *psFile = tVoyage.nDelivered ? tVoyage.psSignedPath : tVoyage.psObjectPath;

        if (asprintf(&psMsg, "Current voyage: %s -> %s\nReward: %d\nObject: %s\n",
                     tVoyage.psObject, tVoyage.psDestination, tVoyage.nReward, psFile ? baseName(psFile) : "None") < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
    } else {
        printF("Current voyage: None\n");
    }

    psMsg = NULL;
    if (asprintf(&psMsg, "\nCurrent location: %s\n", pstShip->psLocation ? pstShip->psLocation : "None") < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
    return 0;
}

/***********************************************
 * @Name: cmdDeliver
 * @Def: DELIVER. Only when docked at the destination of the active voyage.
 *       Sends the object to the island (DELIVERY transfer), receives it back
 *       stamped with the island's glyph (SIGNED transfer) and keeps the
 *       stamped image as proof for Ithaca.
 * @Arg: In/Out: pstShip ship state (must be docked at the destination)
 *       In: nArgc, ppsArgv unused
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdDeliver(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;

    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];
    char sMd5[MD5_LENGTH + 1];
    char *psRequest = NULL;
    char *psSigned = NULL;
    char *psMsg = NULL;
    int nSize = 0;
    int nLen;
    int nSent;
    int nRes;

    if (!pstShip->nHasVoyage) {
        printF("Error: you have no active voyage.\n");
        return -1;
    }
    if (pstShip->stVoyage.nDelivered) {
        printF("Error: the object has already been delivered. Return to Ithaca to claim the reward.\n");
        return -1;
    }
    if (!isDocked(pstShip)) {
        printF("Error: you are not docked at any island.\n");
        return -1;
    }

    if (strcasecmp(pstShip->psLocation, pstShip->stVoyage.psDestination) != 0) {
        if (asprintf(&psMsg, "Error: %s is not the destination of the voyage (%s).\n", pstShip->psLocation, pstShip->stVoyage.psDestination) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
        return -1;
    }

    //check if object missing (error prevention) and prepare file
    if (pstShip->stVoyage.psObjectPath == NULL || prepareFile(pstShip->stVoyage.psObjectPath, &nSize, sMd5) != 0) {
        printF("Error: the object is missing from the cargo.\n");
        return -1;
    }

    if (asprintf(&psMsg, "Delivering %s to %s...\n", pstShip->stVoyage.psObject, pstShip->psLocation) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);

    //send <VoyageID>&<Object> request (DELIVER)
    nLen = asprintf(&psRequest, "%d&%s", pstShip->stVoyage.nId, pstShip->stVoyage.psObject);
    if (nLen < 0) {
        printE("Error: out of memory.\n");
        return -1;
    }
    nSent = sendFrame(pstShip->nIslandFd, TYPE_DELIVER, FLAG_REQUEST, psRequest, nLen);
    free(psRequest);
    if (nSent != 0) {
        return islandLost(pstShip);
    }

    //send file (as client)
    nRes = sendFile(pstShip->nIslandFd, "DELIVERY", pstShip->stVoyage.psObjectPath, nSize, sMd5, 0, pstShip->pnStop);
    if (nRes == TRANSFER_LOST) {
        return islandLost(pstShip);
    }

    if (nRes == TRANSFER_OK) {
        psMsg = NULL;
        if (asprintf(&psMsg, "Object transferred correctly.\n\n%s is stamping the object...\n", pstShip->psLocation) < 0) {
            psMsg = NULL;
        }
        printAndFree(psMsg);
    }

    //receive stamped image
    if (recvFrame(pstShip->nIslandFd, &stFrame) != 1) {
        return islandLost(pstShip);
    }

    if (nRes == TRANSFER_OK && stFrame.ucType == TYPE_FILE_HEADER) {
        nRes = receiveFileFrom(pstShip->nIslandFd, &stFrame, "SIGNED", pstShip->stConfig.psFilePath, &psSigned, pstShip->pnStop);
        if (nRes == TRANSFER_LOST || recvFrame(pstShip->nIslandFd, &stFrame) != 1) {    //receive deliver ok/err frame
            free(psSigned);
            return islandLost(pstShip);
        }
    }

    if (stFrame.ucType != TYPE_DELIVER) {
        free(psSigned);
        return islandLost(pstShip);
    }

    frameDataToString(&stFrame, sData, sizeof(sData));
    if (stFrame.ucFlags != FLAGS_OK) {
        sayError(sData);
        free(psSigned);
        return -1;
    }

    if (psSigned == NULL) {
        sayError("the stamped object was not received");
        return -1;
    }

    free(pstShip->stVoyage.psSignedPath);
    pstShip->stVoyage.psSignedPath = psSigned;
    pstShip->stVoyage.nDelivered = 1;
    
    //save state once image received
    saveState(pstShip);

    psMsg = NULL;
    if (asprintf(&psMsg, "Stamped object received.\n\nDelivery completed.\nThe mark of %s has been obtained.\n",
                 pstShip->psLocation) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);
    return 0;
}

/***********************************************
 * @Name: ithacaLost
 * @Def: Reports a lost connection with Ithaca and closes the socket.
 * @Arg: In/Out: pstShip ship state
 * @Ret: Always -1, so callers can write "return ithacaLost(pstShip);".
 ***********************************************/
int ithacaLost(tShip *pstShip) {
    reportLost(pstShip, "Ithaca");
    closeSocket(&pstShip->nIthacaFd);
    return -1;
}

/***********************************************
 * @Name: cmdClaim
 * @Def: CLAIM. Only when connected to Ithaca after delivering the object.
 *       Sends the stamped image (CLAIM transfer) as proof of the delivery;
 *       if Ithaca accepts it, the reward is added to the gold and the voyage
 *       ends.
 * @Arg: In/Out: pstShip ship state (must be connected to Ithaca)
 *       In: nArgc, ppsArgv unused
 * @Ret: 0 on success, -1 on error (message already printed).
 ***********************************************/
int cmdClaim(tShip *pstShip, int nArgc, char *ppsArgv[]) {
    (void)nArgc;
    (void)ppsArgv;

    tFrame stFrame;
    char sData[FRAME_DATA_SIZE + 1];
    char sMd5[MD5_LENGTH + 1];
    char sId[FRAME_DATA_SIZE + 1];
    char *psMsg = NULL;
    char *psOk;
    char *psReward;
    int nSize = 0;
    int nLen;
    int nReward;
    int nRes;

    if (pstShip->nIthacaFd < 0) {
        printF("Error: not connected to Ithaca.\n");
        return -1;
    }
    if (!pstShip->nHasVoyage) {
        printF("Error: you have no active voyage.\n");
        return -1;
    }
    if (!pstShip->stVoyage.nDelivered) {
        printF("Error: the object has not been delivered yet.\n");
        return -1;
    }
    //check if object missing
    if (pstShip->stVoyage.psSignedPath == NULL || prepareFile(pstShip->stVoyage.psSignedPath, &nSize, sMd5) != 0) {
        printF("Error: the stamped object is missing from the cargo.\n");
        return -1;
    }

    if (asprintf(&psMsg, "Presenting the stamped %s...\n", pstShip->stVoyage.psObject) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);

    //send <VoyageID> frame
    nLen = snprintf(sId, sizeof(sId), "%d", pstShip->stVoyage.nId);
    if (sendFrame(pstShip->nIthacaFd, TYPE_CLAIM, FLAG_REQUEST, sId, nLen) != 0) {
        return ithacaLost(pstShip);
    }

    //send file (as client)
    nRes = sendFile(pstShip->nIthacaFd, "CLAIM", pstShip->stVoyage.psSignedPath, nSize, sMd5, 0, pstShip->pnStop);
    if (nRes == TRANSFER_LOST) {
        return ithacaLost(pstShip);
    }
    if (nRes == TRANSFER_OK) {
        printF("\nObject transferred correctly.\n");
    }

    //get response from ithaca
    if (recvFrame(pstShip->nIthacaFd, &stFrame) != 1 || stFrame.ucType != TYPE_CLAIM) {
        return ithacaLost(pstShip);
    }
    frameDataToString(&stFrame, sData, sizeof(sData));
    if (stFrame.ucFlags != FLAGS_OK) {
        sayError(sData);
        return -1;
    }

    //split OK&<Reward>
    psOk = strtok(sData, "&");
    psReward = strtok(NULL, "&");
    if (psOk == NULL || psReward == NULL) {
        printF("Error: malformed reply from Ithaca.\n");
        return -1;
    }
    nReward = atoi(psReward);
    pstShip->nMoney += nReward;

    psMsg = NULL;
    if (asprintf(&psMsg, "Glyph of %s verified.\n\nVoyage %d completed.\nReward received: %d gold.\n",
                 pstShip->stVoyage.psDestination, pstShip->stVoyage.nId, nReward) < 0) {
        psMsg = NULL;
    }
    printAndFree(psMsg);

    //ship completed voyage, can now accept new one
    clearVoyage(pstShip);
    saveState(pstShip);
    return 0;
}