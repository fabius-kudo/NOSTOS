/***********************************************
 *
 * @File : port_config.c
 * @Purpose : Parsing functions for island data
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 3/10/26
 *
 ***********************************************/

#include "port_config.h"

/***********************************************
 *
 * @Name: parseIsland
 * @Def: Parses an island configuration file and populates a tIsland struct.
 * @Arg: In: psIslandsPath path to the island configuration file
 * @Ret: Returns populated tIsland structure.
 *
 ***********************************************/
tIsland parseIsland(char *psIslandsPath) {
    int nFd = 0;
    int nCount = 0;
    char *psBuf = NULL;
    char *psBufCopy = NULL;
    char *psLine = NULL;
    tIsland stIsland;
    memset(&stIsland, 0, sizeof(stIsland));

    nFd = open(psIslandsPath, O_RDONLY);
    if (0 > nFd) {
        write(STDERR_FILENO, "Error: failed to open island file\n", strlen("Error: failed to open island file\n"));
        exit(EXIT_FAILURE);
    }

    psBuf = readDynamic(nFd, 0);
    close(nFd);
    if (NULL == psBuf) {
        write(STDERR_FILENO, "Error: failed reading island file\n", strlen("Error: failed reading island file\n"));
        exit(EXIT_FAILURE);
    }

    //strtok breaks the string so count on a copy
    psBufCopy = dupString(psBuf);
    if (NULL == psBufCopy) {
        free(psBuf);
        write(STDERR_FILENO, "Error: malloc failed\n", strlen("Error: malloc failed\n"));
        exit(EXIT_FAILURE);
    }

    //count lines after marker
    psLine = strtok(psBufCopy, "\n");
    while (psLine != NULL && strcmp(psLine, "--- ROUTES ---") != 0) {
        psLine = strtok(NULL, "\n");
    }
    if (psLine != NULL) {
        psLine = strtok(NULL, "\n");
        while (psLine != NULL) {
            nCount++;
            psLine = strtok(NULL, "\n");
        }
    }
    free(psBufCopy);

    //real pass
    stIsland.psName = dupString(strtok(psBuf, "\n"));
    stIsland.psPath = dupString(strtok(NULL, "\n"));
    stIsland.psIpAddress = dupString(strtok(NULL, " \n"));
    stIsland.nPort = atoi(strtok(NULL, " \n"));
    stIsland.nMaxCapacity = atoi(strtok(NULL, " \n"));

    //skip ROUTES line
    strtok(NULL, "\n");

    stIsland.pstRoutes = malloc(sizeof(tRoute) * nCount);
    if (!stIsland.pstRoutes && nCount > 0) {
        write(STDERR_FILENO, "Error: malloc failed\n", strlen("Error: malloc failed\n"));
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < nCount; i++) {
        stIsland.pstRoutes[i].psName       = dupString(strtok(NULL, " \n"));
        stIsland.pstRoutes[i].psIpAddress = dupString(strtok(NULL, " \n"));
        stIsland.pstRoutes[i].nPort       = atoi(strtok(NULL, " \n"));
    }
    stIsland.nNumRoutes = nCount;

    free(psBuf);
    return stIsland;
}

/***********************************************
 *
 * @Name: freeIsland
 * @Def: Frees dynamically allocated memory in a tIsland struct.
 * @Arg: In: stIsland tIsland structure to free
 * @Ret: None.
 *
 ***********************************************/
void freeIsland(tIsland stIsland) {
    free(stIsland.psName);
    free(stIsland.psPath);
    free(stIsland.psIpAddress);
    for (int i = 0; i < stIsland.nNumRoutes; i++) {
        free(stIsland.pstRoutes[i].psName);
        free(stIsland.pstRoutes[i].psIpAddress);
    }
    free(stIsland.pstRoutes);
}

/***********************************************
 *
 * @Name: parseStock
 * @Def: Reads binary stock file into a dynamically allocated array of products.
 * @Arg: In: stock_path path to stock data file
 *       Out: num_products pointer to store total product count
 * @Ret: Returns array of tProduct structs, or NULL/exits on error.
 *
 ***********************************************/
tProduct *parseStock(char *stock_path, int *num_products) {
    int nFd = 0;
    int nCount = 0;
    tProduct *pstProducts = NULL;
    tProduct *pstTmp = NULL;
    tProduct stTemp;

    nFd = open(stock_path, O_RDONLY);
    if (nFd < 0) {
        write(STDERR_FILENO, "Error: failed to open stock file\n", strlen("Error: failed to open stock file\n"));
        exit(EXIT_FAILURE);
    }

    //read structs until no full one left
    while (read(nFd, &stTemp, sizeof(tProduct)) == (ssize_t)sizeof(tProduct)) {
        pstTmp = realloc(pstProducts, sizeof(tProduct) * (nCount + 1));
        if (!pstTmp) {
            free(pstProducts);
            close(nFd);
            write(STDERR_FILENO, "Error: malloc failed\n", strlen("Error: malloc failed\n"));
            exit(EXIT_FAILURE);
        }
        pstProducts = pstTmp;
        pstProducts[nCount++] = stTemp;
    }

    close(nFd);
    *num_products = nCount;
    return pstProducts;
}

/***********************************************
 *
 * @Name: filterRoutes
 * @Def: Filters valid island route configurations using the SPHRAGIS library.
 * @Arg: In/Out: pstIsland pointer to the island structure to filter
 * @Ret: Returns remaining route count on success, or -1 on failure.
 *
 ***********************************************/
int filterRoutes(tIsland *pstIsland) {
    int nRes = 0;
    SPHRAGIS_Island stTmp;

    stTmp.name = pstIsland->psName;
    stTmp.known_island_count = pstIsland->nNumRoutes;
    stTmp.known_islands = NULL;

    //plain array with the names of the routes
    if (pstIsland->nNumRoutes > 0) {
        stTmp.known_islands = malloc(pstIsland->nNumRoutes * sizeof(char *));
        if (!stTmp.known_islands) return -1;
        memset(stTmp.known_islands, 0, pstIsland->nNumRoutes * sizeof(char *));

        for (int i = 0; i < pstIsland->nNumRoutes; i++) {
            stTmp.known_islands[i] = dupString(pstIsland->pstRoutes[i].psName);
            if (!stTmp.known_islands[i]) {
                for (int j = 0; j < i; j++) free(stTmp.known_islands[j]);
                free(stTmp.known_islands);
                return -1;
            }
        }
    }

    nRes = SPHRAGIS_filter_island_configuration(&stTmp);
    //invalid island or count
    if (nRes < 0) {
        for (int i = 0; i < pstIsland->nNumRoutes; i++) free(stTmp.known_islands[i]);
        free(stTmp.known_islands);
        return -1;
    }

    //kept routes stay in order
    int k = 0;
    for (int i = 0; i < pstIsland->nNumRoutes; i++) {
        if (k < nRes && strcmp(stTmp.known_islands[k], pstIsland->pstRoutes[i].psName) == 0) {
            //move kept route forward
            pstIsland->pstRoutes[k++] = pstIsland->pstRoutes[i];
        } else {
            //not valid, free it
            free(pstIsland->pstRoutes[i].psName);
            free(pstIsland->pstRoutes[i].psIpAddress);
        }
    }
    pstIsland->nNumRoutes = nRes;

    //free name copies
    for (int i = 0; i < nRes; i++) free(stTmp.known_islands[i]);
    free(stTmp.known_islands);
    return nRes;
}