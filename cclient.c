/******************************************************************************
* myClient.c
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
#include <poll.h>
#include "pollLib.h"
#include <errno.h>
#include "handleTable.h"

#define MAXBUF 1400
#define DEBUG_FLAG 1

/////////////////////////////////
void sendToServer(int socketNum);
int readFromStdin(uint8_t * buffer);
void checkArgs(int argc, char * argv[]);
void processStdin(int socketNum, char *name); 
void processMsgFromServer(int socketNum);
void clientControl(int socketNum, char *name); 

////////////////////////////////////
int init(char *name, int socketNum);
void mSend(char *senderName, char *destName, char *msg, int socketNum);
void mcRecv(uint8_t *buffer); 
void cSend(char *senderName, int destCount, char **destinations, char *msg, int socketNum);
void l(int fd);
void b(int fd, char *name, char *msg);	
void bRecv(uint8_t *buffer);
 
/////////////////////////////////
int main(int argc, char * argv[])
{
	int socketNum = 0;
	
	checkArgs(argc, argv);

	socketNum = tcpClientSetup(argv[2], argv[3], DEBUG_FLAG);
	
	if (!init(argv[1], socketNum)) clientControl(socketNum, argv[1]); 
	
	close(socketNum);
	
	return 0;
}

/////////////////////////////////
void processStdin(int socketNum, char *name){
    	uint8_t flag = 0, buffer[MAXBUF];
	int numHandles = 0;
	char *piece, *msg, *handles[8], copy[MAXBUF];	

	readFromStdin(buffer);	
	strcpy(copy, (char *)buffer);
	piece = strtok(copy, " \t\r\n");
	
	if (!piece){
		printf("Provide a command\n");
		goto out;
	}
		
	if (!strcmp(piece, "%m") || !strcmp(piece, "%M")){
		flag = 5;
		numHandles = 1;
	}

	if (!strcmp(piece, "%c") || !strcmp(piece, "%C")){
		flag = 6;
		piece = strtok(NULL, " \t\r\n");
		if (!piece){
			printf("Provide number of handles\n");
			goto out;
		}
		
		numHandles = atoi(piece);
		if (numHandles < 2 || numHandles > 9){
			printf("Number of handles out of range (2-9)\n");
			goto out;
		}
	}

	if (!strcmp(piece, "%l") || !strcmp(piece, "%L")){
		flag = 10;
		numHandles = 0;
	}
	
	if (!strcmp(piece, "%b") || !strcmp(piece, "%B")){
		flag = 4;
		numHandles = 0;
	}	
	
	if (!flag){
		printf("Invalid command type\n");
		goto out;
	}
	
	for (int i = 0; i < numHandles; i++){
		handles[i] = strtok(NULL, " \t\r\n");
		if (!handles[i]){
			printf("Invalid command args\n");
			goto out;
		}
	}	

	msg = strtok(NULL, "");
	if (!msg) msg = "";
	uint8_t ten = 10;

	switch (flag){
		case 4: 
			b(socketNum, name, msg);
			break;
		case 5:
			mSend(name, handles[0], msg, socketNum);
			break;
		case 6:
			cSend(name, numHandles, handles, msg, socketNum);
			break;
		case 10:
			sendPDU(socketNum, &ten, 1);
			break;
		default:				
			break;	
	}

out:
	printf("$: ");
	fflush(stdout);
	return;
}

void processMsgFromServer(int socketNum){
    	uint8_t buffer[MAXBUF];
    	int recvBytes = recvPDU(socketNum, buffer, MAXBUF);
	
    	if (recvBytes == 0){
        	printf("Server terminated\n");
        	exit(0);
    	}

    	if (recvBytes >= MAXBUF) recvBytes = MAXBUF - 1; // cut off excess b/c too large
    	buffer[recvBytes] = '\0';
	
	uint8_t flag, badHandleLen, badHandleName[101];
	uint32_t handleCount;
	memcpy(&flag, buffer, 1);
	switch(flag){
		case 4:
			bRecv(buffer);
			break;
		case 5:
			mcRecv(buffer);
			break;
		case 6:
			mcRecv(buffer);
			break;
		case 7:
			memcpy(&badHandleLen, (buffer + 1), 1);
			memcpy(badHandleName, (buffer + 2), badHandleLen);
			badHandleName[badHandleLen] = '\0';
			printf("Client with handle %s does not exist\n", badHandleName);
			break;
		case 11:
			memcpy(&handleCount, (buffer + 1), 4);
			handleCount = ntohl(handleCount);
			printf("Handle count: %u\n", handleCount);	
			l(socketNum);
			break;
		default:
			break;
	}
	
	printf("$: ");
	fflush(stdout);
	
	return;
}

void clientControl(int socketNum, char *name){
    	struct pollfd fds[2];

    	fds[0].fd = STDIN_FILENO;
    	fds[0].events = POLLIN;


    	fds[1].fd = socketNum;
    	fds[1].events = POLLIN;

	printf("$: ");
	fflush(stdout);
    	while (true){
        	int ready = poll(fds, 2, -1);
        	if (ready < 0){
            		if (errno == EINTR) continue;
            		perror("poll");
         	   	exit(-1);
        	}

        	if (fds[1].revents & (POLLHUP | POLLERR)){
            		printf("Server terminated\n");
            		exit(0);
        	}

        	if (fds[1].revents & POLLIN){
            		processMsgFromServer(socketNum);
        	}

        	if (fds[0].revents & POLLIN) processStdin(socketNum, name);
    	}
	
	return;
}

////////////////////////////////////
int init(char *name, int socketNum){
	uint8_t buffer[MAXBUF], serverResponse[MAXBUF], handleLen = strlen(name);	
		
	if (!handleLen || handleLen > 100){
		printf("Invalid handle, handle longer than 100 characters: %s\n", name);
		return -1;
	}
	
	buffer[0] = 1;
	buffer[1] = handleLen; 
	memcpy(&buffer[2], name, handleLen);

	sendPDU(socketNum, buffer, (2 + handleLen));
	 
	while (true){
		int bytesRecv = recvPDU(socketNum, serverResponse, MAXBUF);
		uint8_t flag;
		if (!bytesRecv){
			printf("Server terminated before registering\n");
			exit(1);
		}

		if (bytesRecv < 0) return -1;
		if (bytesRecv < 1) continue;
		
		memcpy(&flag, serverResponse, 1);
		if (flag == 2){
			printf("Client successfully registered\n");
			return 0;
		}
		if (flag == 3){
			printf("Handle already in use: %s\n", name);
			return -1;
		}
	}

	return 0;
}

void mSend(char *senderName, char *destName, char *msg, int socketNum){
        uint8_t buffer[MAXBUF];
        uint8_t sendLen = (uint8_t) strlen(senderName);
        uint8_t destLen = (uint8_t) strlen(destName);
        int total = (int) strlen(msg);
        int offset = 0;

        if (sendLen > 100) return;
        if (destLen > 100) return;

	while (true){
        	int chunk = total - offset;
	        if (chunk > 199) chunk = 199;
       		if (chunk < 0) chunk = 0;

        	int i = 0;
        	buffer[i] = 5; i++;
        	buffer[i] = sendLen; i++;
       		memcpy((buffer + i), senderName, sendLen); i += sendLen;
        	buffer[i] = 1; i++;
        	buffer[i] = destLen; i++;
        	memcpy((buffer + i), destName, destLen); i += destLen;
        	memcpy((buffer + i), (msg + offset), chunk); i += chunk;
        	buffer[i] = '\0'; i++;

        	sendPDU(socketNum, buffer, i);

        	offset += chunk;
        	if (offset >= total) break;
	}
	
	return;        
}

void cSend(char *senderName, int destCount, char **destinations, char *msg, int socketNum){
        uint8_t buffer[MAXBUF];
        uint8_t sendLen = (uint8_t)strlen(senderName);
        int total = (int)strlen(msg);
        int offset = 0;

        if (destCount < 2 || destCount > 9) return;
        if (!sendLen || sendLen > 100) return;
	
	while (true){
	        int chunk = total - offset;
	        if (chunk > 199) chunk = 199;
        	if (chunk < 0) chunk = 0;

        	int i = 0;
        	buffer[i] = 6; i++;
        	buffer[i] = sendLen; i++;
        	memcpy((buffer + i), senderName, sendLen); i += sendLen;
        	buffer[i] = (uint8_t)destCount; i++;

        	for (int d = 0; d < destCount; d++){
                	uint8_t dlen = (uint8_t)strlen(destinations[d]);
                	buffer[i] = dlen; i++;
                	memcpy((buffer + i), destinations[d], dlen); i += dlen;
        	}

        	memcpy((buffer + i), (msg + offset), chunk); i += chunk;
        	buffer[i] = '\0'; i++;

        	sendPDU(socketNum, buffer, i);

        	offset += chunk;
        	if (offset >= total) break;
	}

	return;	
}

void b(int fd, char *name, char *msg){
        uint8_t buffer[MAXBUF];
        uint8_t nameLen = (uint8_t)strlen(name);
        int total = (int)strlen(msg);
        int offset = 0;

        if (nameLen > 100) return;

	while(true){
        	int chunk = total - offset;
        	if (chunk > 199) chunk = 199;
        	if (chunk < 0) chunk = 0;

        	int i = 0;
        	buffer[i++] = 4;

        	memcpy((buffer + i), &nameLen, 1); i++;
        	memcpy((buffer + i), name, nameLen); i += nameLen;
        	memcpy((buffer + i), (msg + offset), chunk); i += chunk;
        	buffer[i] = '\0'; i++;

        	sendPDU(fd, buffer, i);

        	offset += chunk;
        	if (offset >= total) break;
	}
	
	return;
}

void mcRecv(uint8_t *buffer){
        uint8_t sourceLen, destCount, destLen;
	char sourceName[101], msg[201];
	int i = 1, msgLen;

        memcpy(&sourceLen, (buffer + i), 1); i++;
        memcpy(sourceName, (buffer + i), sourceLen);
        sourceName[sourceLen] = '\0';
        i += sourceLen;
        memcpy(&destCount, (buffer + i), 1); i++;

        for (int d = 0; d < destCount; d++){
                memcpy(&destLen, (buffer + i), 1);
    		i++;
                i += destLen;
        }
        
	msgLen = strlen((char *)(buffer + i));
        memcpy(msg, (buffer + i), msgLen + 1);

        printf("%s: %s\n", sourceName, msg);
        fflush(stdout);
	
	return;
}

void l(int fd){
	uint8_t buffer[MAXBUF];
	uint8_t flag = -1, nameLen;
	char name[101];
	int bytesRecv;

	while (flag != 13){
		bytesRecv = recvPDU(fd, buffer, MAXBUF);
		if (!bytesRecv){
			printf("Server terminated before finishing\n");
			exit(1);
		}
		
		if (bytesRecv < 0){
			printf("Bytes received < 0 quitting\n");
			return;
		}

		if (bytesRecv < 1) continue;
		
		memcpy(&flag, buffer, 1);
		if (flag == 12){
			memcpy(&nameLen, (buffer + 1), 1);
			memcpy(name, (buffer + 2), nameLen);
			name[nameLen] = '\0';		
			printf("\tClient: %s\n", name);
		}
	}

	return;
}

void bRecv(uint8_t *buffer){
        uint8_t senderLen;
        char senderName[101], *msg;
        int i = 1;

        memcpy(&senderLen, (buffer + i), 1); i++;
        memcpy(senderName, (buffer + i), senderLen);
        senderName[senderLen] = '\0'; i += senderLen;
        msg = (char *)(buffer + i);

        printf("%s: %s\n", senderName, msg);
        fflush(stdout);

	return;
}

///////////////////////////////////
int readFromStdin(uint8_t * buffer)
{
	char aChar = 0;
	int inputLen = 0;        
	
	// Important you don't input more characters than you have space 
	buffer[0] = '\0';
	while (inputLen < (1399) && aChar != '\n')
	{
		aChar = getchar();
		if (aChar != '\n')
		{
			buffer[inputLen] = aChar;
			inputLen++;
		}
	}
	
	// Null terminate the string
	buffer[inputLen] = '\0';
	inputLen++;
	
	return inputLen;
}

void checkArgs(int argc, char * argv[])
{
	/* check command line arguments  */
	if (argc != 4)
	{
		printf("usage: %s handle-name host-name port-number \n", argv[0]);
		exit(1);
	}
}
