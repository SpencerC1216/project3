#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "list.h"

static void copyName(char*dst, const char *src) {
  strncpy(dst, src, NAME_LEN -1);
  dst[NAME_LEN - 1] = '\0';
}

//insert link at the first location
struct node* insertFirstU(struct node *head, int socket, char *username) {
  if (findU(head, username) != NULL) {
    printf("Duplicate: %s\n", username);
    return head;
  }
  struct node *link = malloc(sizeof(struct node));
  if (link == NULL) {
    perror("malloc");
    return head;
  }
  link->socket = socket;
  copyName(link->username, username);
  link->next = head;
  return link;
}

//find a link with given user
struct node* findU(struct node *head, const char* username) {

  for (struct node *cur = head; cur != NULL; cur = cur->next)
    if (strcmp(cur->username, username) == 0)
      return cur;
  return NULL;
}

struct node* findUBySocket(struct node *head, int socket) {

  for (struct node *cur = head; cur != NULL; cur = cur->next)
    if (cur->socket == socket)
      return cur;
  return NULL;
}

struct node* removeU(struct node *head, int socket) {
  struct node **pp = &head;
  while (*pp != NULL){
    if ((*pp)->socket == socket) {
      struct node *dead = *pp;
      *pp = dead->next;
      free(dead);
      break;
    }
    pp = &(*pp)->next;
  }
  return head;
}
void freeUsers(struct node *head) {
  while (head != NULL) {
    struct node *next = head->next;
    free(head);
    head = next;
  }
}

struct room* createRoom(struct room *head, const char *name) {
  if (findRoom(head, name) != NULL)
  return head;

  struct room *r = malloc(sizeof(struct room));
  if (r == NULL) {
    perror("malloc");
    return head;
  }
  copyName(r->name, name);
  r->members = NULL;
  r->next = NULL;

  if (head == NULL)
    return r;
  struct room *cur = head;
  while (cur->next != NULL)
    cur = cur->next;
  cur->next = r;
  return head;
}

struct room* findRoom(struct room *head, const char *name) {
  for (struct room *cur = head; cur != NULL; cur = cur->next)
    if (strcmp(cur->name, name) ==0)
      return cur;
  return NULL;
}

int isMember(struct room *room, int socket) {
  if (room == NULL)
    return 0;
  return findUBySocket(room->members, socket) != NULL;
}

int addToRoom(struct room *room, int socket, const char *username) {
  if (room == NULL || isMember(room, socket))
    return 0;
  struct node *m = malloc(sizeof(struct node));
  if (m == NULL){
    perror("malloc");
    return 0;
  }
  m->socket = socket;
  copyName(m->username, username);
  m->next = room->members;
  room->members = m;
  return 1;

}
int removeFromRoom(struct room *room, int socket){
  if (room == NULL || !isMember(room, socket))
    return 0;
  room->members = removeU(room->members, socket);
  return 1;
}
void removeFromAllRooms(struct room *head, int socket) {
  for (struct room *cur = head; cur != NULL; cur = cur->next)
    removeFromRoom(cur, socket);
}

int shareRoom(struct room *head, int sock1, int sock2) {
  for (struct room *cur = head; cur != NULL; cur = cur->next)
    if (isMember(cur, sock1) && isMember(cur, sock2))
      return 1;
  return 0;
}

void freeRooms(struct room *head) {
  while (head != NULL) {
    struct room *next = head->next;
    freeUsers(head->members);
    free(head);
    head = next;
  }
}
static int dmMatches(struct dm *d, int a, int b) {
  return (d->sock1 == a && d->sock2 == b) || (d->sock1 == b && d->sock2 ==a);
}

struct dm* addDM(struct dm *head, int sock1, int sock2){
  if (dmExists(head, sock1, sock2))
    return head;
  struct dm *d = malloc(sizeof(struct dm));
  if (d == NULL) {
    return head;
  }
  d->sock1 = sock1;
  d->sock2 = sock2;
  d->next = head;
  return d;
}
int dmExists(struct dm *head, int sock1, int sock2) {
  for (struct dm *cur = head; cur != NULL; cur = cur->next)
  if (dmMatches(cur, sock1, sock2))
    return 1;
  return 0;

}
struct dm* removeDM(struct dm*head, int sock1, int sock2) {
  struct dm **pp = &head;
  while (*pp != NULL) {
    if (dmMatches(*pp, sock1, sock2)) {
      struct dm *dead = *pp;
      *pp = dead->next;
      free(dead);
      break;
    }
    pp = &(*pp)->next;
  }
  return head;
}
struct dm* removeAllDMs(struct dm *head, int socket) {
  struct dm **pp = &head;
  while (*pp != NULL) {
    if ((*pp)->sock1 == socket || (*pp)->sock2 == socket) {
      struct dm *dead = *pp;
      *pp = dead->next;
      free(dead);
    } else {
      pp = &(*pp)->next;
    }
  }
  return head;
}

void freeDMs(struct dm *head) {
  while (head != NULL) {
    struct dm *next = head->next;
    free(head);
    head = next;
  }
}

void renameUser(struct node *users, struct room *rooms, int socket, const char *newname) {
  struct node *u = findUBySocket(users, socket);
  if (u != NULL)
    copyName(u->username, newname);

  for (struct room *r = rooms; r != NULL; r = r->next) {
    struct node *m = findUBySocket(r->members, socket);
    if (m != NULL)
      copyName(m->username, newname);
  }
}
