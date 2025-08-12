
#ifndef LINKEDLIST_H
#define LINKEDLIST_H

#include <stdint.h>

#define MSS 1012 // MSS = Maximum Segment Size aka max lengt
typedef struct {
   uint32_t ack;
   uint32_t seq;
   uint16_t length;
   uint8_t flags;
   uint8_t unused;
   uint8_t payload[MSS];
} packet;

// Define the Node structure to hold a packet
struct Node {
    packet pkt;  // Use `packet` as the type for the struct field
    struct Node* next;
};

// Define the LinkedList structure to encapsulate the head pointer
struct LinkedList {
    struct Node* head;
};

// Function declarations
void initList(struct LinkedList* list);
void removePackets(struct LinkedList* list, int ack);
int getSize(struct LinkedList* list);
void insert_in_order(struct LinkedList *list, packet new_packet);
void send_removePackets(struct LinkedList* list, u_int32_t ack);
uint32_t receive_write_removePackets(struct LinkedList* list, int curr_seq);
void display(struct LinkedList *list);


#endif // LINKEDLIST_H