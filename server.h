#ifndef SERVER_H
#define SERVER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <signal.h>
#include <sys/wait.h>
#include <netdb.h>
#include <ctype.h>
#include <pthread.h>

#include "list.h"

#define MAX_READERS 25
#define TRUE   1
#define FALSE  0
#define PORT 8888
#define delimiters " \t\r\n"
#define max_clients  30
#define DEFAULT_ROOM "Lobby"
#define MAXBUFF   2096
#define BACKLOG 2

extern int numReaders;
extern pthread_mutex_t rw_lock;
extern pthread_mutex_t mutex;
extern struct node *head;
extern struct room *rooms;
extern struct dm   *dms;
extern const char *server_MOTD;

int get_server_socket(void);
int start_server(int serv_socket, int backlog);
int accept_client(int serv_sock);
void sigintHandler(int sig_num);
void *client_receive(void *ptr);

void reader_lock(void);
void reader_unlock(void);
void writer_lock(void);
void writer_unlock(void);

#endif