/***********************************************
 *
 * @File : file_transfer.c
 * @Purpose : Sending and receiving image files with the frame protocol
 *            (header 0x20, READY 0x22, data 0x21, final ACK 0x23)
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 21/11/26
 *
 ***********************************************/

#define _GNU_SOURCE
#include <stdio.h>

#include "file_transfer.h"

//steps:
// 1. sender HEADER 0x20 "KIND&FileName&Size&MD5"
// 2. receiver READY 0x22  OK, or error 
// 3. sender DATA 0x21
// 4. receiver ACK 0x23  OK, SIZE_ERROR or MD5_ERROR

/***********************************************
 *
 * @Name: isStopped
 * @Def: Checks the stop flag of a transfer.
 * @Arg: In: pnStop stop flag of the caller, or NULL if it has none
 * @Ret: Returns 1 if the transfer must stop, 0 otherwise.
 *
 ***********************************************/
int isStopped(const int *pnStop) {
    return pnStop != NULL && *pnStop != 0;
}

/***********************************************
 *
 * @Name: computeMd5
 * @Def: Computes the MD5 of a file by running the system command md5sum in
 *       a child process. Its output is redirected to a pipe and the first 32
 *       characters (the hash) are read from it.
 * @Arg: In: psPath path of the file
 *       Out: psMd5 buffer of at least MD5_LENGTH + 1 bytes for the hash
 * @Ret: Returns 0 on success, -1 on error.
 *
 ***********************************************/
int computeMd5(const char *psPath, char *psMd5) {
    int anPipe[2];
    int nRead = 0;
    int nBytes;
    int nStatus = 0;
    pid_t nPid;

    if (pipe(anPipe) < 0) {
        return -1;
    }

    nPid = fork();
    if (nPid < 0) {
        close(anPipe[0]);   //read
        close(anPipe[1]);   //write
        return -1;
    }

    if (nPid == 0) {    //child
        close(anPipe[0]);
        dup2(anPipe[1], STDOUT_FILENO);     //stdout now goes to pipe
        close(anPipe[1]);
        execlp("md5sum", "md5sum", psPath, (char *)NULL);   //run md5sum command on file
        exit(EXIT_FAILURE);
    }

    //parent
    close(anPipe[1]);   //only reads
    nBytes = read(anPipe[0], psMd5 + nRead, MD5_LENGTH - nRead);    //read hash
    //loop in case hash dosnt arrrive in one part
    while (nBytes > 0 && nRead + nBytes < MD5_LENGTH) {
        nRead += nBytes;
        nBytes = read(anPipe[0], psMd5 + nRead, MD5_LENGTH - nRead);
    }
    if (nBytes > 0) {
        nRead += nBytes;
    }
    close(anPipe[0]);
    waitpid(nPid, &nStatus, 0);

    if (nRead != MD5_LENGTH || !WIFEXITED(nStatus) || WEXITSTATUS(nStatus) != 0) {
        return -1;
    }
    psMd5[MD5_LENGTH] = '\0';
    return 0;
}

/***********************************************
 *
 * @Name: getFileSize
 * @Def: Counts the bytes of a file by reading it whole.
 * @Arg: In: psPath path of the file
 * @Ret: Returns the size in bytes, or -1 if it cannot be read.
 *
 ***********************************************/
int getFileSize(const char *psPath) {
    unsigned char aucBuf[FRAME_DATA_SIZE];
    int nSize = 0;
    int nBytes;
    int nFd = open(psPath, O_RDONLY);

    if (nFd < 0) {
        return -1;
    }
    nBytes = read(nFd, aucBuf, sizeof(aucBuf));
    while (nBytes > 0) {
        nSize += nBytes;
        nBytes = read(nFd, aucBuf, sizeof(aucBuf));
    }
    close(nFd);
    if (nBytes < 0) {
        return -1;
    }
    return nSize;
}

/***********************************************
 *
 * @Name: prepareFile
 * @Def: Gets the size and the MD5 of a file before sending it. Done before
 *       any frame is sent, so a missing file can still be reported as a
 *       normal error instead of breaking the transfer halfway.
 * @Arg: In: psPath path of the file
 *       Out: pnSize size of the file in bytes
 *       Out: psMd5 buffer of at least MD5_LENGTH + 1 bytes for the hash
 * @Ret: Returns 0 if the file can be sent, -1 otherwise.
 *
 ***********************************************/
int prepareFile(const char *psPath, int *pnSize, char *psMd5) {
    *pnSize = getFileSize(psPath);
    if (*pnSize <= 0) {
        return -1;
    }
    return computeMd5(psPath, psMd5);
}

/***********************************************
 *
 * @Name: baseName
 * @Def: Returns the file name of a path, without its folders.
 * @Arg: In: psPath path of the file
 * @Ret: Pointer to the file name inside psPath.
 *
 ***********************************************/
const char *baseName(const char *psPath) {
    const char *psSlash = strrchr(psPath, '/');

    if (psSlash == NULL) {
        return psPath;
    }
    return psSlash + 1;
}

/***********************************************
 *
 * @Name: sendFile
 * @Def: Sends a file: header, waits for READY, sends the data frames and
 *       waits for the final ACK. The size and the MD5 come from prepareFile.
 * @Arg: In: nFd connected socket
 *       In: psKind transfer kind written in the header (OBJECT, DELIVERY, SIGNED, CLAIM)
 *       In: psPath path of the file to send
 *       In: nSize size of the file, from prepareFile
 *       In: psMd5 MD5 of the file, from prepareFile
 *       In: nAsServer 1 when Ithaca or an island sends, 0 when Odysseus sends
 *       In: pnStop stop flag checked between frames, or NULL
 * @Ret: TRANSFER_OK, TRANSFER_REJECTED or TRANSFER_LOST.
 *
 ***********************************************/
int sendFile(int nFd, const char *psKind, const char *psPath, int nSize, const char *psMd5, int nAsServer, const int *pnStop) {
    unsigned char ucHeaderFlags = nAsServer ? FLAG_RESPONSE : FLAG_REQUEST;
    unsigned char ucDataFlags = nAsServer ? (FLAG_RESPONSE | FLAG_BINARY) : FLAG_BINARY;
    unsigned char aucBlock[FRAME_DATA_SIZE];
    char sHeader[FRAME_DATA_SIZE + 1];
    int nRemaining = nSize;
    int nFileFd;
    int nLen;
    int nBlock;
    int nGot;
    tFrame stFrame;

    //1 Header: <KIND>&<FileName>&<FileSize>&<MD5SUM>
    nLen = snprintf(sHeader, sizeof(sHeader), "%s&%s&%d&%s", psKind, baseName(psPath), nSize, psMd5);
    if (nLen < 0 || nLen > FRAME_DATA_SIZE) {
        return TRANSFER_REJECTED;
    }
    if (sendFrame(nFd, TYPE_FILE_HEADER, ucHeaderFlags, sHeader, nLen) != 0) {
        return TRANSFER_LOST;
    }

    //2 wait for READY
    //The receiver says if it can store the file
    if (recvFrame(nFd, &stFrame) != 1 || stFrame.ucType != TYPE_FILE_READY) {
        return TRANSFER_LOST;
    }
    if (stFrame.ucFlags != FLAGS_OK) {
        return TRANSFER_REJECTED;
    }

    //3 send DATA
    nFileFd = open(psPath, O_RDONLY);
    while (nRemaining > 0) {
        if (isStopped(pnStop)) {    //check if ctrl+c in between frames (odysseus)
            if (nFileFd >= 0) {
                close(nFileFd);
            }
            return TRANSFER_LOST;
        }
        nBlock = nRemaining < FRAME_DATA_SIZE ? nRemaining : FRAME_DATA_SIZE;

        //Zeroes sent if file shorter,etc
        nGot = 0;
        if (nFileFd >= 0) {
            nGot = read(nFileFd, aucBlock, nBlock); //read next block of file
        }
        if (nGot < nBlock) {
            memset(aucBlock + (nGot > 0 ? nGot : 0), 0, nBlock - (nGot > 0 ? nGot : 0)); //pad with zeroes
        }

        //send next piece of file
        if (sendFrame(nFd, TYPE_FILE_DATA, ucDataFlags, aucBlock, nBlock) != 0) {
            if (nFileFd >= 0) {
                close(nFileFd);
            }
            return TRANSFER_LOST;
        }
        nRemaining -= nBlock;
    }
    if (nFileFd >= 0) {
        close(nFileFd);
    }

    //4 The receiver checked the size and the MD5
    if (recvFrame(nFd, &stFrame) != 1 || stFrame.ucType != TYPE_FILE_ACK) {
        return TRANSFER_LOST;
    }
    if (stFrame.ucFlags != FLAGS_OK) {
        return TRANSFER_REJECTED;
    }
    return TRANSFER_OK;
}


/***********************************************
 *
 * @Name: isMd5Text
 * @Def: Checks that a text is 32 hexadecimal characters.
 * @Arg: In: psText text to check
 * @Ret: Returns 1 if it is, 0 otherwise.
 *
 ***********************************************/
int isMd5Text(const char *psText) {
    int i;

    //check if all char hexadecimal
    for (i = 0; psText[i] != '\0'; i++) {
        if (!((psText[i] >= '0' && psText[i] <= '9') || (psText[i] >= 'a' && psText[i] <= 'f') ||
              (psText[i] >= 'A' && psText[i] <= 'F'))) {
            return 0;
        }
    }
    return i == MD5_LENGTH; //return if length is 32 chars
}

/***********************************************
 *
 * @Name: receiveFile
 * @Def: Receives a file: reads the header, answers READY, stores the data
 *       frames in the given folder, checks size and MD5 and answers the
 *       final ACK. A file that fails the check is removed.
 * @Arg: In: nFd connected socket
 *       In: psKind transfer kind expected in the header
 *       In: psDir folder where the file is stored
 *       Out: ppsPath path of the stored file (the caller frees it), or NULL
 *       In: pnStop stop flag checked between frames, or NULL
 * @Ret: TRANSFER_OK, TRANSFER_REJECTED or TRANSFER_LOST.
 *
 ***********************************************/
int receiveFile(int nFd, const char *psKind, const char *psDir, char **ppsPath, const int *pnStop) {
    tFrame stHeader;

    *ppsPath = NULL;
    if (recvFrame(nFd, &stHeader) != 1) {
        return TRANSFER_LOST;
    }
    return receiveFileFrom(nFd, &stHeader, psKind, psDir, ppsPath, pnStop);
}

/***********************************************
 *
 * @Name: rejectFile
 * @Def: Refuses a transfer the other side has already started: reads its
 *       header and answers READY with an error, so no data frames follow
 *       and the connection stays in step.
 * @Arg: In: nFd connected socket
 *       In: psReason reason sent in the READY frame
 * @Ret: TRANSFER_REJECTED, or TRANSFER_LOST if the header did not arrive.
 *
 ***********************************************/
int rejectFile(int nFd, const char *psReason) {
    tFrame stHeader;

    if (recvFrame(nFd, &stHeader) != 1 || stHeader.ucType != TYPE_FILE_HEADER) {
        return TRANSFER_LOST;
    }
    if (sendTextFrame(nFd, TYPE_FILE_READY, FLAGS_ERR, psReason) != 0) {
        return TRANSFER_LOST;
    }
    return TRANSFER_REJECTED;
}

/***********************************************
 *
 * @Name: receiveFileFrom
 * @Def: Same as receiveFile, for when the header frame has already been read
 *       (the caller had to look at it to know a file was coming).
 * @Arg: In: nFd connected socket
 *       In: pstHeader header frame already received
 *       In: psKind transfer kind expected in the header
 *       In: psDir folder where the file is stored
 *       Out: ppsPath path of the stored file (the caller frees it), or NULL
 *       In: pnStop stop flag checked between frames, or NULL
 * @Ret: TRANSFER_OK, TRANSFER_REJECTED or TRANSFER_LOST.
 *
 ***********************************************/
int receiveFileFrom(int nFd, const tFrame *pstHeader, const char *psKind, const char *psDir, char **ppsPath, const int *pnStop) {
    char sData[FRAME_DATA_SIZE + 1];
    char sMd5[MD5_LENGTH + 1];
    char sExpectedMd5[MD5_LENGTH + 1];
    char *psFileKind;
    char *psName;
    char *psSize;
    char *psMd5;
    char *psPath = NULL;
    int nSize;
    int nFrames;
    int nTotal = 0;
    int nFileFd;
    int nWriteOk = 1;
    tFrame stFrame;

    *ppsPath = NULL;

    //split header: <KIND>&<FileName>&<FileSize>&<MD5SUM>
    if (pstHeader->ucType != TYPE_FILE_HEADER) {
        return TRANSFER_LOST;
    }
    frameDataToString(pstHeader, sData, sizeof(sData));
    psFileKind = strtok(sData, "&");
    psName = strtok(NULL, "&");
    psSize = strtok(NULL, "&");
    psMd5 = strtok(NULL, "&");
    if (psFileKind == NULL || psName == NULL || psSize == NULL || psMd5 == NULL ||
        strcmp(psFileKind, psKind) != 0 || !isMd5Text(psMd5) || atoi(psSize) <= 0) {
        //nothing has been sent yet
        sendTextFrame(nFd, TYPE_FILE_READY, FLAGS_ERR, "INVALID_HEADER");
        return TRANSFER_REJECTED;
    }
    nSize = atoi(psSize);
    strcpy(sExpectedMd5, psMd5);

    if (asprintf(&psPath, "%s/%s", psDir, psName) < 0) {
        sendTextFrame(nFd, TYPE_FILE_READY, FLAGS_ERR, "INTERNAL_ERROR");
        return TRANSFER_REJECTED;
    }

    //2 create file, answer READY
    nFileFd = open(psPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (nFileFd < 0) {
        free(psPath);
        sendTextFrame(nFd, TYPE_FILE_READY, FLAGS_ERR, "CANNOT_STORE_FILE");
        return TRANSFER_REJECTED;
    }
    if (sendTextFrame(nFd, TYPE_FILE_READY, FLAGS_OK, "READY") != 0) {
        close(nFileFd);
        unlink(psPath);
        free(psPath);
        return TRANSFER_LOST;
    }

    //3 
    //N = size/253 rounded up
    nFrames = (nSize + FRAME_DATA_SIZE - 1) / FRAME_DATA_SIZE;
    for (int i = 0; i < nFrames; i++) {
        //ctrl+c or connection lost
        if (isStopped(pnStop) || recvFrame(nFd, &stFrame) != 1 || stFrame.ucType != TYPE_FILE_DATA) {
            close(nFileFd);
            unlink(psPath);
            free(psPath);
            return TRANSFER_LOST;
        }
        //write data to file
        if (write(nFileFd, stFrame.aucData, stFrame.ucDataLength) != stFrame.ucDataLength) {
            //keep reading rest of frames
            nWriteOk = 0;
        }
        nTotal += stFrame.ucDataLength;
    }
    close(nFileFd);

    //4 check size and MD5, answer ACK
    if (nTotal != nSize || !nWriteOk) {
        unlink(psPath);
        free(psPath);
        if (sendTextFrame(nFd, TYPE_FILE_ACK, FLAGS_ERR, "SIZE_ERROR") != 0) {
            return TRANSFER_LOST;
        }
        return TRANSFER_REJECTED;
    }
    if (computeMd5(psPath, sMd5) != 0 || strcasecmp(sMd5, sExpectedMd5) != 0) {
        unlink(psPath);
        free(psPath);
        if (sendTextFrame(nFd, TYPE_FILE_ACK, FLAGS_ERR, "MD5_ERROR") != 0) {
            return TRANSFER_LOST;
        }
        return TRANSFER_REJECTED;
    }

    if (sendTextFrame(nFd, TYPE_FILE_ACK, FLAGS_OK, "OK") != 0) {
        unlink(psPath);
        free(psPath);
        return TRANSFER_LOST;
    }
    *ppsPath = psPath;
    return TRANSFER_OK;
}