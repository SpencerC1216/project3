#ifndef LIST_H
#define LIST_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

#define NAME_LEN 30

struct node {
   char username[NAME_LEN];
   int socket;
   struct node *next;
};

struct room {
   char name[NAME_LEN];
   struct node *members;
   struct room *next;
};

struct dm {
   int sock1;
   int sock2;
   struct dm *next;
};

// ---- users ----
struct node* insertFirstU(struct node *head, int socket, char *username);
struct node* findU(struct node *head, const char *username);
struct node* findUBySocket(struct node *head, int socket);
struct node* removeU(struct node *head, int socket);
void freeUsers(struct node *head);

// ---- rooms ----
struct room* createRoom(struct room *head, const char *name);
struct room* findRoom(struct room *head, const char *name);
int  isMember(struct room *room, int socket);
int  addToRoom(struct room *room, int socket, const char *username);
int  removeFromRoom(struct room *room, int socket);
void removeFromAllRooms(struct room *head, int socket);
int  shareRoom(struct room *head, int sock1, int sock2);
void freeRooms(struct room *head);

// ---- direct messages ----
struct dm* addDM(struct dm *head, int sock1, int sock2);
int  dmExists(struct dm *head, int sock1, int sock2);
struct dm* removeDM(struct dm *head, int sock1, int sock2);
struct dm* removeAllDMs(struct dm *head, int socket);
void freeDMs(struct dm *head);

// ---- misc ----
void renameUser(struct node *users, struct room *rooms, int socket, const char *newname);

#endif