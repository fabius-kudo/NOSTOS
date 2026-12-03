/***********************************************
 *
 * @File : client_list.h
 * @Purpose : Keeps track of the client threads of a server, so they can be
 *            woken and joined before the server frees its shared data
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 11/11/26
 *
 ***********************************************/

#ifndef CLIENT_LIST_H
#define CLIENT_LIST_H

#include <pthread.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/socket.h>
#include "socket_utils.h"
typedef struct tClientNode {
    pthread_t tThreadId;
    int nFd;
    int nDone;
    void *pvData;
    struct tClientList *pstList;
    struct tClientNode *pstNext;
} tClientNode;

typedef struct tClientList {
    pthread_mutex_t stMutex;
    tClientNode *pstHead;
} tClientList;

void clientListInit(tClientList *pstList);
tClientNode *clientListAdd(tClientList *pstList, int nFd, void *pvData);
void clientListDrop(tClientList *pstList, tClientNode *pstNode);
void clientListMarkDone(tClientNode *pstNode);
void clientListWake(tClientList *pstList);
void clientListReap(tClientList *pstList, int nAll);
void clientListDestroy(tClientList *pstList);

#endif