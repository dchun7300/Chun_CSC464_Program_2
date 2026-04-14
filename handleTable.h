#ifndef HANDLE_TABLE_H
#define HANDLE_TABLE_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

int handleTableInit();
int addHandle(char *name, int fd);
int rmHandle(int targetFd);
int present(char *name);
int getFd(char *name);
int getCount();
char *indexToName(int i);		
void cleanup();

#endif

