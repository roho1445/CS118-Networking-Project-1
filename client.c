#include <sys/socket.h>
#include <arpa/inet.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include "linkedlist.h"
#include <stdbool.h>
#include <sys/time.h>


// Diagnostic messages
#define RECV 0
#define SEND 1
#define RTOS 2
#define DUPA 3


static inline void print_diag(packet* pkt, int diag) {
    switch (diag) {
    case RECV:
        fprintf(stderr, "RECV");
        break;
    case SEND:
        fprintf(stderr, "SEND");
        break;
    case RTOS:
        fprintf(stderr, "RTOS");
        break;
    case DUPA:
        fprintf(stderr, "DUPS");
        break;
    }


    bool syn = pkt->flags & 0b01;
    bool ack = pkt->flags & 0b10;
    fprintf(stderr, " %u ACK %u SIZE %hu FLAGS ", ntohl(pkt->seq),
            ntohl(pkt->ack), ntohs(pkt->length));
    if (!syn && !ack) {
        fprintf(stderr, "NONE");
    } else {
        if (syn) {
            fprintf(stderr, "SYN ");
        }
        if (ack) {
            fprintf(stderr, "ACK ");
        }
    }
    fprintf(stderr, "\n");
}




int main(int argc, char* argv[])
{
   //printf("HELLOOOO\n");
 
   /* Initialize Linked List Buffer */
   struct LinkedList send_buffer;
   initList(&send_buffer);

   struct LinkedList receive_buffer;
   initList(&receive_buffer);


   struct timeval last_ack, curr;

   /* Create socket */
   int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
                     // use IPv4  use UDP
   
   


   //Make socket and stdin non-blocking
   int flags = fcntl(sockfd, F_GETFL);
   flags |= O_NONBLOCK;
   fcntl(sockfd, F_SETFL, flags);
   fcntl(STDIN_FILENO, F_SETFL, flags);


   


   /* Construct server address */
   struct sockaddr_in serveraddr;
   serveraddr.sin_family = AF_INET; // use IPv4
   if(strcmp(argv[1], "localhost") == 0)
      serveraddr.sin_addr.s_addr = inet_addr("127.0.0.1");
   else
      serveraddr.sin_addr.s_addr = inet_addr(argv[1]);
   


   // Set sending port
   int SEND_PORT = atoi(argv[2]);
   serveraddr.sin_port = htons(SEND_PORT); // Big endian
   
   /* Create buffer to store incoming data */
   int BUF_SIZE = 1024;
   char server_buf[BUF_SIZE];
   socklen_t serversize = sizeof(serveraddr); // Temp buffer for recvfrom API
   
   //printf("DECLARATIONS MADE\n");




   
   //THREE WAY HANDSHAKE

   //Send syn from client ot server
   packet syn = {0};
   syn.flags = 0b00000001;
   syn.seq = htonl(1000); //COME BACK AND FIX TO RAND
   int did_send = sendto(sockfd, &syn, sizeof(syn), 0,
                        (struct sockaddr *)&serveraddr, sizeof(serveraddr));
   if (did_send < 0) {
        return errno;  // Return the error code on failure
   }
   print_diag(&syn, SEND);
   

   //Recieve ACK/SYN from server -- ADD LOOP
   packet syn_ack = {0};
   int bytes_received = -1;
   do{
      bytes_received = recvfrom(sockfd, &syn_ack, sizeof(syn_ack), 0,
                                 (struct sockaddr *)&serveraddr, &serversize);
   } while (bytes_received <= 0);
   print_diag(&syn_ack, RECV);
   gettimeofday(&last_ack, NULL);

   //Send back final packet
   packet final_ack = {0};
   final_ack.seq = htonl(ntohl(syn.seq) + 1);
   final_ack.flags = 0b00000010;
   final_ack.ack = htonl(ntohl(syn_ack.seq) + 1);
   // Read in Payload if needed
   /*
   int bytes_read = read(STDIN_FILENO, final_ack.payload, MSS);
   if(bytes_read == -1)
      final_ack.length = htons(0);
   else
   {
      final_ack.length = htons(bytes_read);
      insert_in_order(&send_buffer, final_ack);
   }*/
      
   did_send = sendto(sockfd, &final_ack, sizeof(final_ack), 0,
                          (struct sockaddr *)&serveraddr, sizeof(serveraddr));
   if (did_send < 0) return errno;  // Return the error code on failure
   print_diag(&final_ack, SEND);
   
   //HANDSHAKE COMPLETE



   //Update next seq number based on syn seq sent
   u_int32_t next_byte_expected = ntohl(final_ack.ack);
   u_int32_t next_seq_to_send = ntohl(final_ack.seq) + 1;

   
   u_int32_t curr_ack = syn_ack.ack;
   int consecutive_ack_count = 1;
   
   /* Infinite Loop to listen to server response */
   for(;;)
   {
      //printf("client is in infinite loop\n");
      /* Listen for response from server */
      packet received_packet = {0};
      bytes_received = -1;
      bytes_received = recvfrom(sockfd, &received_packet, sizeof(received_packet), 0,
                                 (struct sockaddr *)&serveraddr, &serversize);

      bool send_ack_packet = false;
      if(bytes_received > 0)
      {
         print_diag(&received_packet, RECV);

         //printf("CLIENT RECEIVED PACKET WITH DATA\n");
         //if(ntohs(received_packet.length) > 0)
            //write(STDOUT_FILENO, received_packet.payload, ntohs(received_packet.length));

         bool received_ack_flag = (received_packet.flags >> 1) & 1;

         if(received_ack_flag) //ACK flag is on
         {

            gettimeofday(&last_ack, NULL);
            if(ntohl(received_packet.ack) == curr_ack)
            {
               consecutive_ack_count += 1;
               if(consecutive_ack_count >= 3 && getSize(&send_buffer) > 0)
               {
                  did_send = sendto(sockfd, &send_buffer.head->pkt, sizeof(send_buffer.head->pkt), 0,
                        (struct sockaddr *)&serveraddr, sizeof(serveraddr));
                  if (did_send < 0) return errno;  // Return the error code on failure
               }

            }
            else
            {
               curr_ack = ntohl(received_packet.ack);
               consecutive_ack_count = 1;
            }


            //do linear scan of all packets in sending buffer and remove any packet with seq less than ack
            send_removePackets(&send_buffer, ntohl(received_packet.ack));
         }

         //Place received packet in receive buffer
            //Do buffer operations
         insert_in_order(&receive_buffer, received_packet);
         //printf("RECEIVE BUFFER:\n");
         //display(&receive_buffer);
         next_byte_expected = receive_write_removePackets(&receive_buffer, next_byte_expected);
         
         //Send acknowledgement - only if not a dedicated ack
         if(ntohs(received_packet.length) > 0)
         {
            if(getSize(&send_buffer) == 20) //IF send buffer full, send dedicated ack packet
            {
               packet dedicated_ack = {0};
               dedicated_ack.ack = htonl(next_byte_expected);
               dedicated_ack.flags = 0b00000010;
               dedicated_ack.seq = htons(next_seq_to_send);
               print_diag(&dedicated_ack, SEND);
               did_send = sendto(sockfd, &dedicated_ack, sizeof(dedicated_ack), 0,
                              (struct sockaddr *)&serveraddr, sizeof(serveraddr));
               if (did_send < 0) return errno;  // Return the error code on failure
               continue;
            }
            else //Send packet with data and put into send buffer
            {
               send_ack_packet = true;
            }
         }
         
      }

      //do retransmission if above 1 sec and no data received
      gettimeofday(&curr, NULL);
      if(curr.tv_usec - last_ack.tv_usec >= 1000000)
      {
         if(getSize(&send_buffer) > 0)
         {
            //retransmit packet with lowest seq
            did_send = sendto(sockfd, &send_buffer.head->pkt, sizeof(send_buffer.head->pkt), 0,
                     (struct sockaddr *)&serveraddr, sizeof(serveraddr));
            if (did_send < 0) return errno;  // Return the error code on failure
         }
         else
         {
            gettimeofday(&last_ack, NULL);
         }
      }

      

      /* Send data to server */
      packet sending_packet = {0};
      if(getSize(&send_buffer) < 20)
      {
         int bytes_read = read(STDIN_FILENO, sending_packet.payload, MSS);
         if(bytes_read <= 0)
            sending_packet.length = htons(0);
         else
            sending_packet.length = htons(bytes_read);
         
         if(send_ack_packet)
            sending_packet.flags = 0b00000010;
         sending_packet.ack = htonl(next_byte_expected);

         if (bytes_read > 0 || send_ack_packet)
         {
            sending_packet.seq = htonl(next_seq_to_send);
            next_seq_to_send += ntohs(sending_packet.length);
            print_diag(&sending_packet, SEND);
            if(ntohs(sending_packet.length) > 0)
               insert_in_order(&send_buffer, sending_packet);
            did_send = sendto(sockfd, &sending_packet, sizeof(sending_packet), 0,
                           (struct sockaddr *)&serveraddr, sizeof(serveraddr));
            if (did_send < 0) return errno;
         }
      }
   }




   /* You're done! Terminate the connection */
   close(sockfd);
   return 0;
}
