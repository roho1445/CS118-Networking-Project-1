#include <sys/socket.h>
#include <arpa/inet.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <sys/time.h>
#include "linkedlist.h"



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


int main(int argc, char* argv[]) {
   /* Initialize Linked List Buffer */
   struct LinkedList send_buffer;
   initList(&send_buffer);

   struct LinkedList receive_buffer;
   initList(&receive_buffer);

   //printf("HELLO ITS SERVER\n");
   /* Create socket */
   int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
                     // use IPv4  use UDP


   //Make socket and stdin non-blocking
   int flags = fcntl(sockfd, F_GETFL);
   flags |= O_NONBLOCK;
   fcntl(sockfd, F_SETFL, flags);
   fcntl(STDIN_FILENO, F_SETFL, flags);


   /* Construct our address */
   struct sockaddr_in servaddr;
   servaddr.sin_family = AF_INET; // use IPv4
   servaddr.sin_addr.s_addr = INADDR_ANY; // accept all connections
                           // same as inet_addr("0.0.0.0")
                                    // "Address string to network bytes"
   //printf("HELLO ITS SERVER1\n");
   // Set receiving port
   int PORT = atoi(argv[1]);
   servaddr.sin_port = htons(PORT); // Big endian
   //printf("HELLO ITS SERVER22\n");


   /* Let operating system know about our config */
   int did_bind = bind(sockfd, (struct sockaddr*) &servaddr,
                     sizeof(servaddr));
   // Error if did_bind < 0 :(
   if (did_bind < 0)
      return errno;


   /* Create buffer to store incoming data */
   int BUF_SIZE = 1024;
   char client_buf[BUF_SIZE];
   struct sockaddr_in clientaddr; // Same information, but about client
   socklen_t clientsize = sizeof(clientaddr);

   struct timeval last_ack, curr;

   /* THREE WAY HANDSHAKE */

   //Conduct 3-way handshake - listen for syn from client
   packet received_syn = {0};
   int bytes_received;
   do {
      bytes_received = recvfrom(sockfd, &received_syn, sizeof(received_syn), 0,
                                    (struct sockaddr *)&clientaddr, &clientsize);
   } while (bytes_received <= 0);
   print_diag(&received_syn, RECV);

   //Send data to client
   packet syn_ack_to_client = {0};
   syn_ack_to_client.ack = htonl(ntohl(received_syn.seq) + 1);
   syn_ack_to_client.flags = 0b00000011;
   syn_ack_to_client.seq = htonl(2000); //make rand again

   int did_send = sendto(sockfd, &syn_ack_to_client, sizeof(syn_ack_to_client), 0,
                          (struct sockaddr *)&clientaddr, sizeof(clientaddr));
   if (did_send < 0) {
        return errno;  // Return the error code on failure
   }
   print_diag(&syn_ack_to_client, SEND);

   //Receive final ack
   u_int32_t next_byte_expected;
   bool send_ack_packet = false;
   packet received_final_ack = {0};
   bytes_received = -1;
   do {
      bytes_received = recvfrom(sockfd, &received_final_ack, sizeof(received_final_ack), 0,
                                    (struct sockaddr *)&clientaddr, &clientsize);
   } while (bytes_received <= 0);
   gettimeofday(&last_ack, NULL);
   print_diag(&received_final_ack, RECV);

   if(ntohs(received_final_ack.length) <= 0)
   {
      next_byte_expected = ntohl(received_final_ack.seq) + 1;
   }
   else
   {
      //Place received packet in receive buffer
      insert_in_order(&receive_buffer, received_final_ack);
      next_byte_expected = receive_write_removePackets(&receive_buffer, ntohl(received_final_ack.seq));
   }

   u_int32_t curr_ack = ntohl(received_final_ack.ack);
   int consecutive_ack_count = 1;
   u_int32_t next_seq_to_send = ntohl(received_final_ack.ack); //Update next seq number based on syn seq sent

   //Send acknowledgement - send with next stdin or as dedicated pkt
   if(ntohs(received_final_ack.length) > 0)
         send_ack_packet = true; //SEND ACK WITH NEXT STDIN

   
   /* Send ACK to client if payload recieved from final ack */
   if(send_ack_packet)
   {
      packet ack_packet = {0};
      int bytes_read = read(STDIN_FILENO, ack_packet.payload, MSS);
      if(bytes_read <= 0)
         ack_packet.length = htons(0);
      else
         ack_packet.length = htons(bytes_read);
      
      ack_packet.flags = 0b00000010;
      ack_packet.ack = htonl(next_byte_expected);

      ack_packet.seq = htonl(next_seq_to_send);
      next_seq_to_send += ntohs(ack_packet.length);
      print_diag(&ack_packet, SEND);
      if(ntohs(ack_packet.length) > 0)
         insert_in_order(&send_buffer, ack_packet);
      did_send = sendto(sockfd, &ack_packet, sizeof(ack_packet), 0,
                     (struct sockaddr *)&clientaddr, sizeof(clientaddr));
      if (did_send < 0) return errno;
   }



   /* END OF THREE WAY HANDSHAKE */

   

 
   /* While Loop to listen to server response */
   for(;;)
   {
      //printf("server has entered infinite loop\n");
      /* Listen for response from server */
      packet received_packet = {0};
      bytes_received = -1;
      bytes_received = recvfrom(sockfd, &received_packet, sizeof(received_packet), 0,
                                 (struct sockaddr *)&clientaddr, &clientsize);

      send_ack_packet = false;

      if(bytes_received > 0)
      {
         print_diag(&received_packet, RECV);

         //printf("SERVER RECEIVED PACKET WITH DATA\n");
         //if(ntohs(received_packet.length) > 0)
            //write(STDOUT_FILENO, received_packet.payload, ntohs(received_packet.length));

         bool received_ack_flag = (received_packet.flags >> 1) & 1;

         //printf("Server send buffer size before recieving: %d\n", getSize(&send_buffer));

         if(received_ack_flag) //ACK flag is on
         {
            gettimeofday(&last_ack, NULL);
            if(ntohl(received_packet.ack) == curr_ack)
            {
               consecutive_ack_count += 1;
               if(consecutive_ack_count >= 3 && getSize(&send_buffer) > 0)
               {
                  did_send = sendto(sockfd, &send_buffer.head->pkt, sizeof(send_buffer.head->pkt), 0,
                        (struct sockaddr *)&clientaddr, sizeof(clientaddr));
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
        // printf("Server send buffer size after recieving: %d\n", getSize(&send_buffer));

         //Place received packet in receive buffer
            //Do buffer operations
         insert_in_order(&receive_buffer, received_packet);
         next_byte_expected = receive_write_removePackets(&receive_buffer, next_byte_expected);
         //printf("RECEIVE BUFFER:\n");
         //display(&receive_buffer);
         
         //Send acknowledgement - only if not a dedicated ack
         if(ntohs(received_packet.length) > 0)
         {
            if(getSize(&send_buffer) == 20) //IF send buffer full, send dedicated ack packet
            {
               packet dedicated_ack = {0};
               dedicated_ack.ack = htonl(next_byte_expected);
               dedicated_ack.flags = 0b00000010;
               dedicated_ack.seq = htonl(next_seq_to_send);
               print_diag(&dedicated_ack, RECV);
               did_send = sendto(sockfd, &dedicated_ack, sizeof(dedicated_ack), 0,
                              (struct sockaddr *)&clientaddr, sizeof(clientaddr));
               if (did_send < 0) return errno;  // Return the error code on failure
            }
            else //Send packet with data and put into send buffer
            {
               send_ack_packet = true;
            }
         }
         //break;
         
      }

      //do retransmission if above 1 sec and no data/ack received
      gettimeofday(&curr, NULL);
      if(curr.tv_usec - last_ack.tv_usec >= 1000000)
      {
         if(getSize(&send_buffer) > 0)
         {
            //retransmit packet with lowest seq
            did_send = sendto(sockfd, &send_buffer.head->pkt, sizeof(send_buffer.head->pkt), 0,
                     (struct sockaddr *)&clientaddr, sizeof(clientaddr));
            if (did_send < 0) return errno;  // Return the error code on failure
         }
         else
         {
            gettimeofday(&last_ack, NULL);
         }
      }


      //printf("server is looking to read from stdin\n");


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
                           (struct sockaddr *)&clientaddr, sizeof(clientaddr));
            if (did_send < 0) return errno;
         }
      }
   }



   /* You're done! Terminate the connection */
   close(sockfd);
   return 0;
}
