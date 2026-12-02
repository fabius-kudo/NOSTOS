/***********************************************
 *
 * @File : ship_config.c
 * @Purpose : Parser for the Odysseus application
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 3/10/26
 *
 ***********************************************/

#include "ship_config.h"

/***********************************************
 *
 * @Name: parseOdysseus
 * @Def: Parses the Odysseus configuration file and populates a tOdysseus structure.
 * @Arg: In: psConfigPath path to the configuration file
 * @Ret: Returns populated tOdysseus structure.
 *
 ***********************************************/
tOdysseus parseOdysseus(char * psConfigPath) {
    int nFd = 0;
    char *psBuf = NULL;
    tOdysseus stOd;
    
    memset(&stOd, 0, sizeof(stOd)); //like malloc and all pointers NULL

    nFd = open(psConfigPath, O_RDONLY);
    if (nFd < 0) {
        write(STDERR_FILENO, "Error: failed opening config file\n", 34);
        exit(EXIT_FAILURE);
    }

    //Read whole file into buffer
    psBuf = readDynamic(nFd,0);
    close(nFd);
    if (!psBuf) {
        write(STDERR_FILENO, "Error: malloc failed opening config file\n", 40);
        exit(EXIT_FAILURE);
    }

    stOd.psName = dupString(strtok(psBuf, " \n"));
    stOd.psFilePath = dupString(strtok(NULL, " \n"));
    stOd.psIthacaIp = dupString(strtok(NULL, " \n"));
    stOd.nIthacaPort = atoi(strtok(NULL, " \n"));

    stOd.psIslandName = dupString(strtok(NULL, " \n"));
    stOd.psIslandIp = dupString(strtok(NULL, " \n"));
    stOd.nIslandPort = atoi(strtok(NULL, " \n"));

    stOd.nInitialMoney = atoi(strtok(NULL, " \n"));
    stOd.nNumFoodItems = atoi(strtok(NULL, " \n"));

    stOd.pstFoodSupplies = malloc(sizeof(tFood) * stOd.nNumFoodItems);
    if (!stOd.pstFoodSupplies && stOd.nNumFoodItems > 0) {
        write(STDERR_FILENO, "Error: malloc failed\n", 21);
        exit(EXIT_FAILURE);
    }
    for (int i = 0; i < stOd.nNumFoodItems; i++) {
        stOd.pstFoodSupplies[i].psProduct  = dupString(strtok(NULL, " \n"));
        stOd.pstFoodSupplies[i].nQuantity = atoi(strtok(NULL, " \n"));
    }

    free(psBuf);   //free after copies made
    return stOd;

}

/***********************************************
 *
 * @Name: initShip
 * @Def: Builds the runtime ship state from the parsed config: no connections,
 *       the initial gold, and the starting island as the only known island.
 *       The ship takes ownership of the config's strings.
 * @Arg: Out: pstShip ship to initialise
 *       In: stConfig parsed configuration (its memory now belongs to the ship)
 * @Ret: Returns 0 on success, or -1 if memory allocation fails (the caller
 *       must then call releaseShip).
 *
 ***********************************************/
int initShip(tShip *pstShip, tOdysseus stConfig) {
    memset(pstShip, 0, sizeof(*pstShip));
    pstShip->nIthacaFd = -1;
    pstShip->nIslandFd = -1;
    pstShip->stConfig = stConfig;   //give ship config
    pstShip->nMoney = stConfig.nInitialMoney;

    pstShip->pstIslands = malloc(sizeof(tKnownIsland));
    if (pstShip->pstIslands == NULL) {
        return -1;
    }
    memset(pstShip->pstIslands, 0, sizeof(tKnownIsland));
    
    pstShip->pstIslands[0].sName = dupString(stConfig.psIslandName);
    pstShip->pstIslands[0].sIp = dupString(stConfig.psIslandIp);
    pstShip->pstIslands[0].nPort = stConfig.nIslandPort;
    if (pstShip->pstIslands[0].sName == NULL || pstShip->pstIslands[0].sIp == NULL) {
        return -1;      //caller runs releaseShip
    }
    pstShip->nNumIslands = 1;
    return 0;
}

/***********************************************
 *
 * @Name: freeOdysseus
 * @Def: Frees all dynamically allocated memory inside a tOdysseus structure.
 * @Arg: In/Out: pstOd pointer to tOdysseus structure to free
 * @Ret: None.
 *
 ***********************************************/
void freeOdysseus(tOdysseus *pstOd) {
    if (pstOd != NULL) {
        free(pstOd->psName);
        free(pstOd->psFilePath);
        free(pstOd->psIthacaIp);
        free(pstOd->psIslandName);
        free(pstOd->psIslandIp);

        if (pstOd->pstFoodSupplies != NULL) {
            for (int i = 0; i < pstOd->nNumFoodItems; i++) {
                free(pstOd->pstFoodSupplies[i].psProduct);
            }
            free(pstOd->pstFoodSupplies);
        }

        // Reset memory to prevent dangling pointers
        memset(pstOd, 0, sizeof(*pstOd));
    }
}