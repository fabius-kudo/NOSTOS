/***********************************************
 *
 * @File : custom_io.h
 * @Purpose : Header file for th e dynamic memory management functions
 * @Author : Elvar Nói Leistner, Daiki Fabius Kudo
 * @Date : 3/10/26
 *
 ***********************************************/

#ifndef CUSTOM_IO_H
#define CUSTOM_IO_H

// System Includes
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

#define printF(x) write(STDOUT_FILENO, x, strlen(x))
#define printE(x) write(STDERR_FILENO, x, strlen(x))

char *readDynamic(int nFd, int nUntilNewline);
char *dupString(const char *psSource);
void printAndFree(char *psMsg);

#endif  //CUSTOM_IO_H