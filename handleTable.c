#include "handleTable.h"

typedef struct{
        int fd;
        char name[101];
} client;

static client *clients = NULL;
static int capacity = 200;
static int count = 0;

void cleanup(){
	free(clients);
}

void listEntries(){
        printf("\t*HANDLE TABLE ENTRIES*\n");
        for (int i = 0; i < count; i++){
                printf("\t\tclient fd: %d\n", clients[i].fd);
        }

        return;
}

int present(char *name){
	if (!count) return 0;
	for (int i = 0; i < count; i++){
		if (!strcmp(clients[i].name, name)) return 1;
        }
	
	return 0;	
}

int getFd(char *name){
	for (int i = 0; i < count; i++){
		if (!strcmp(clients[i].name, name)) return clients[i].fd;
	}

	return -1;
}

int getCount(){
	return count;
}

char *indexToName(int i){
	return clients[i].name;
}

int handleTableInit(){
        clients = malloc(capacity * sizeof(client));
        if (clients == NULL) return -1;
        printf("Client list successfully intialized\n");
        return 0;
}

int addHandle(char *name, int fd){
        if (!clients){
		printf("Client list is NULL\n");
		return -1;
	}

	if (present(name)){
		printf("Name already in use rejecting client\n");
		return -1;
	}

        if (count >= capacity){
                capacity *= 2;
		printf("Increasing table size to %d\n", capacity);
                clients = realloc(clients, (capacity * sizeof(client)));
                if (!clients) return -1;
        }

        strcpy(clients[count].name, name);
        clients[count].fd = fd;
        count++;

        return 0;
}

int rmHandle(int targetFd){
        for (int i = 0; i < count; i++){
                if (clients[i].fd == targetFd){
                        clients[i] = clients[count - 1];
                        count--;
                        return 0;
                }
        }

        return -1;
}

