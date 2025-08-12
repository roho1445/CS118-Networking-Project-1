#include <stdio.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <stdbool.h>
#include <stdint.h>  // Include for uint32_t if you use it in packet
#include "linkedlist.h"  // Include the header file for linked list structure

// Initialize the linked list
void initList(struct LinkedList *list) {
    list->head = NULL;
}

// Append a new packet to the linked list
void insert_in_order(struct LinkedList *list, packet new_packet) {
    // Create a new node
    struct Node *new_node = (struct Node *)malloc(sizeof(struct Node));
    if (new_node == NULL) {
        perror("Failed to allocate memory for new node");
        return;
    }

    new_node->pkt = new_packet;  // Assign the new packet
    new_node->next = NULL;       // Initialize the next pointer to NULL

    // If the list is empty or the new packet should be the new head
    if (list->head == NULL || ntohl(list->head->pkt.seq) >= ntohl(new_packet.seq)) {
        new_node->next = list->head;
        list->head = new_node;
    } else {
        // Traverse the list to find the insertion point

        struct Node *current = list->head;
        while (current->next != NULL && ntohl(current->next->pkt.seq) < ntohl(new_packet.seq)) {
            current = current->next;
        }
        // Insert the new node at the correct position
        new_node->next = current->next;
        current->next = new_node;
    }
}

// Get the size (number of nodes) of the linked list
int getSize(struct LinkedList *list) {
    int size = 0;
    struct Node *current = list->head;

    while (current != NULL) {
        size++;
        current = current->next;
    }

    return size;
}

// Display all packets in the linked list (for debugging)
void display(struct LinkedList *list) {
    struct Node *current = list->head;
    
    while (current != NULL) {
        // Here we print out the details of each packet; customize as needed
        printf("Packet - ACK: %u, SEQ: %u, Length: %u\n", 
               ntohl(current->pkt.ack), ntohl(current->pkt.seq), ntohs(current->pkt.length));
        current = current->next;
    }
}

// Free the memory used by the linked list
void freeList(struct LinkedList *list) {
    struct Node *current = list->head;
    struct Node *next_node;

    while (current != NULL) {
        next_node = current->next;  // Save the next node
        free(current);  // Free the current node
        current = next_node;  // Move to the next node
    }

    list->head = NULL;  // Set head to NULL to indicate the list is empty
}

void send_removePackets(struct LinkedList* list, u_int32_t ack){
    struct Node *current = list->head;
    struct Node *previous = NULL;
    struct Node *next = NULL;

    while (current != NULL) {
        
        if (ntohl(current->pkt.seq) < ack) {  // Found the matching packet
            if (previous == NULL) {
                // Removing the head node
                list->head = current->next;
            } else {
                // Bypass the current node
                previous->next = current->next;
            }
            next = current->next;
            free(current);  // Free the memory of the node
            current = next;
            continue;
            //printf("Removed packet with ACK: %u\n", ack);
        }
        previous = current;
        current = current->next;
    }
}

uint32_t receive_write_removePackets(struct LinkedList* list, int curr_seq){
    struct Node *current = list->head;
    struct Node *previous = NULL;
    struct Node *next_node = NULL;

    while (current != NULL)
    {
        if (ntohl(current->pkt.seq) == curr_seq) // Found the matching packet
        {  
            //print
            write(STDOUT_FILENO, current->pkt.payload, ntohs(current->pkt.length));
            curr_seq += ntohs(current->pkt.length);
            if (previous == NULL)
            {
                // Removing the head node
                list->head = current->next;
            } 
            else
            {
                // Bypass the current node
                previous->next = current->next;
                next_node = current->next;
            }
            free(current);  // Free the memory of the node
            current = next_node;
            continue;
        }
        previous = current;
        current = current->next;
    }

    return curr_seq;  // Exit after removal
}