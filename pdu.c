#include "pdu.h"

int sendPDU(int clientSocket, uint8_t *dataBuffer, int lengthOfData){
        int pdu_len = lengthOfData + 2;
        uint8_t pdu[pdu_len];
        uint16_t netLenData = htons((uint16_t)pdu_len);

        memcpy(pdu, &netLenData, 2);
        memcpy((pdu + 2), dataBuffer, lengthOfData);

        safeSend(clientSocket, pdu, pdu_len, 0);

        return lengthOfData;
}

int recvPDU(int socketNumber, uint8_t *dataBuffer, int bufferSize){
        uint16_t netLenPdu = 0;
        int bytes_recv;

        bytes_recv = recv(socketNumber, &netLenPdu, 2, MSG_WAITALL);
        if (!bytes_recv) return 0;
        if (bytes_recv < 0)
        {
                if (errno == ECONNRESET) return 0;
                exit(-1);
        }

        uint16_t pdu_len = ntohs(netLenPdu);
        if (pdu_len < 2)
        {
                exit(-1);
        }

        int payload_len = ((int)pdu_len) - 2;
        if (payload_len > bufferSize)
        {
                exit(-1);
        }

        if (!payload_len) return 0;

        bytes_recv = recv(socketNumber, dataBuffer, payload_len, MSG_WAITALL);
        if (!bytes_recv) return 0;
        if (bytes_recv < 0)
        {
                if (errno == ECONNRESET) return 0;
                exit(-1);
        }

        return bytes_recv;
}

