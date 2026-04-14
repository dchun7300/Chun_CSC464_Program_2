/******************************************************************************
* myServer.c
* 
* Writen by Prof. Smith, updated Jan 2023
* Use at your own risk.  
*
*****************************************************************************/

#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/time.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <stdint.h>

#include "networks.h"
#include "safeUtil.h"
#include "pdu.h"
#include <stdbool.h>
#include "pollLib.h"
#include <poll.h>
#include "handleTable.h"

#define MAXBUF 1024
#define DEBUG_FLAG 1
#define MAX_CLIENTS 300

//////////////////////////////////////
void recvFromClient(int clientSocket);
int checkArgs(int argc, char *argv[]);
void remove_fd(struct pollfd *fds, int *num_fds, int index);
void addNewSocket(struct pollfd *fds, int *num_fds, int mainServerSocket, int debugFlag);
int processClient(struct pollfd *fds, int *num_fds, int index);
int serverControl(int mainServerSocket);

/////////////////////////////////
int reg(uint8_t *buffer, int fd);
void mcFwd(uint8_t *buffer, int dataLen, int senderFd);	
void lFwd(int fd);
void bFwd(uint8_t *buffer, int datalen, int fd);

////////////////////////////////
int main(int argc, char *argv[])
{
	int mainServerSocket = 0;
	int portNumber = 0;
	
	portNumber = checkArgs(argc, argv);
	
	mainServerSocket = tcpServerSetup(portNumber);

	if (handleTableInit() < 0) return -1;

	serverControl(mainServerSocket);

	cleanup();

	close(mainServerSocket);

	return 0;
}

///////////////////////////////////////////////////////////////
int processClient(struct pollfd *fds, int *num_fds, int index){
	int fd = fds[index].fd; // the target client
	uint8_t buffer[MAXBUF];
	int dataLen = recvPDU(fd, buffer, MAXBUF);
  
	if (dataLen < 0){
        	remove_fd(fds, num_fds, index);
        	return 1;
   	}

    	if (dataLen == 0){
        	printf("Socket %d: connection closed\n", fd);
        	remove_fd(fds, num_fds, index);
		return 1;
    	}

	uint8_t flag;
	memcpy(&flag, buffer, 1);

	switch (flag){
		case 1:
			if (reg(buffer, fd)){ remove_fd(fds, num_fds, index); return 1; }
			break;
		case 4:
			bFwd(buffer, dataLen, fd);
			break;
		case 5:
			mcFwd(buffer, dataLen, fd);
			break;
		case 6:
			mcFwd(buffer, dataLen, fd);
			break;
		case 10:
			lFwd(fd);
			break;
		default:
			break;	
	}
	
	return 0;
}

int serverControl(int mainServerSocket){
    	struct pollfd fds[MAX_CLIENTS];
	int num_fds = 0;
    	fds[num_fds].fd = mainServerSocket;
    	fds[num_fds].events = POLLIN;
    	num_fds++;

    	while (true){
        	int ready = poll(fds, num_fds, -1);       
        	if (ready < 0){
            		if (errno == EINTR) continue;
            		perror("poll");
            		exit(-1);
        	}

        	if (fds[0].revents & POLLIN){
			addNewSocket(fds, &num_fds, mainServerSocket, DEBUG_FLAG);
            		ready--;
        	}

        	for (int i = 1; i < num_fds && ready > 0; i++){
            		if (fds[i].revents & (POLLIN | POLLHUP | POLLERR)){
                		ready--;

                		if (fds[i].revents & (POLLHUP | POLLERR)) {
                    			remove_fd(fds, &num_fds, i);
                    			i--; 
                    			continue;
                		}

                		if (fds[i].revents & POLLIN){
                    			int removed = processClient(fds, &num_fds, i);
                    			if (removed){
                        			i--; 
                        			continue;
                   			}
                		}
            		}
        	}
    }

    return 0;
}

/////////////////////////////////
int reg(uint8_t *buffer, int fd){
	uint8_t handleLen, flag;
	char name[101];

	memcpy(&handleLen, (buffer + 1), 1);
	memcpy(name, (buffer + 2), handleLen);
	
	name[handleLen] = 0;
	
	if (addHandle(name, fd) < 0){
		flag = 3;
		sendPDU(fd, &flag, 1);
		return 1;
	}else{
		flag = 2;
		sendPDU(fd, &flag, 1);
		printf("Client successfully registered\n");
	}
	return 0;
}

void mcFwd(uint8_t *buffer, int dataLen, int senderFd){
        uint8_t sourceLen, destCount, destLen, errorPDU[MAXBUF];
        char destName[101];
        int i = 1, destFd;

        memcpy(&sourceLen, (buffer + i), 1); i++; i += sourceLen;
        memcpy(&destCount, (buffer + i), 1); i++;

        for (int d = 0; d < destCount; d++){
                memcpy(&destLen, (buffer + i), 1); i++;
                memcpy(destName, (buffer + i), destLen); i += destLen;
                destName[destLen] = '\0';

                if (!present(destName)){
                        errorPDU[0] = 7;
                        memcpy((errorPDU + 1), &destLen, 1);
                        memcpy((errorPDU + 2), destName, destLen);
                        sendPDU(senderFd, errorPDU, (2 + destLen));
                        continue;
                }

                destFd = getFd(destName);
                sendPDU(destFd, buffer, dataLen);
        }
	
	return;
}

void lFwd(int fd){
	uint8_t lBuffer[5], handleBuffer[MAXBUF], nameLen, end = 13;
	uint32_t netHandleCount;
	int handleCount;
	char *name;	

	lBuffer[0] = 11;
	handleCount = getCount();	
	netHandleCount = (uint32_t) handleCount;
	netHandleCount = htonl(netHandleCount);
	memcpy((lBuffer + 1), &netHandleCount, 4);
	sendPDU(fd, lBuffer, 5);

	handleBuffer[0] = 12;
	
	for (int i = 0; i < handleCount; i++){
		name = indexToName(i);		
		nameLen = (uint8_t) strlen(name);
		memcpy((handleBuffer + 1), &nameLen, 1);
		memcpy((handleBuffer + 2), name, nameLen);
		sendPDU(fd, handleBuffer, (2 + nameLen));
	} 
	
	sendPDU(fd, &end, 1);
	
	return;
}

void bFwd(uint8_t *buffer, int dataLen, int fd){
	uint8_t sourceLen;
	char sourceName[101], *destName;
	
	memcpy(&sourceLen, (buffer + 1), 1);
	memcpy(sourceName, (buffer + 2), sourceLen);
	sourceName[sourceLen] = '\0';
	
	int handlerCount = getCount(), handlerFd;

	for (int i = 0; i < handlerCount; i++){
		destName = indexToName(i);
		if (strcmp(sourceName, destName) != 0){
			handlerFd = getFd(destName);
			sendPDU(handlerFd, buffer, dataLen);	
		}	
	}

	return;
}

////////////////////////////////////////////////////////////
void remove_fd(struct pollfd *fds, int *num_fds, int index){
    	int fd = fds[index].fd;

	close(fd);
    	fds[index] = fds[*num_fds - 1];
	(*num_fds)--;
	
	rmHandle(fd);
	return;
}

void addNewSocket(struct pollfd *fds, int *num_fds, int serverSocket, int debugFlag){
    	int clientSocket = tcpAccept(serverSocket, debugFlag);
    	if (*num_fds >= MAX_CLIENTS){
        	close(clientSocket);
        	return;
    	}

  	fds[*num_fds].fd = clientSocket;
    	fds[*num_fds].events = POLLIN;
	(*num_fds)++;	

	return;
}

/////////////////////////////////////
void recvFromClient(int clientSocket)
{
	uint8_t dataBuffer[MAXBUF];
	int messageLen = 0;
	
	//now get the data from the client_socket
	if ((messageLen = recvPDU(clientSocket, dataBuffer, MAXBUF)) < 0)
	{
		perror("recv call");
		exit(-1);
	}

	if (messageLen > 0)
	{
		printf("Message received on socket %d, length: %d Data: %s\n", clientSocket, messageLen, dataBuffer);
		
		// send it back to client (just to test sending is working... e.g. debugging)
		messageLen = safeSend(clientSocket, dataBuffer, messageLen, 0);
		printf("Socket %d: msg sent: %d bytes, text: %s\n", clientSocket, messageLen, dataBuffer);
	}
	else
	{
		printf("Socket %d: Connection closed by other side\n", clientSocket);
	}

}



int checkArgs(int argc, char *argv[])
{
	// Checks args and returns port number
	int portNumber = 0;

	if (argc > 2)
	{
		fprintf(stderr, "Usage %s [optional port number]\n", argv[0]);
		exit(-1);
	}
	
	if (argc == 2)
	{
		portNumber = atoi(argv[1]);
	}
	
	return portNumber;
}

