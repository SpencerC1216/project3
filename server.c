
#include "server.h"
 
int chat_serv_sock_fd; //server socket
 
/////////////////////////////////////////////
// USE THESE LOCKS AND COUNTER TO SYNCHRONIZE
 
int numReaders = 0; // keep count of the number of readers
 
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;    // protects numReaders
pthread_mutex_t rw_lock = PTHREAD_MUTEX_INITIALIZER;  // held by a writer, or by the group of readers
 
/////////////////////////////////////////////
 
 
const char *server_MOTD = "Thanks for connecting to the BisonChat Server.\n\nchat>";
 
struct node *head = NULL;    // users
struct room *rooms = NULL;   // rooms
struct dm   *dms = NULL;     // direct connections
 
int main(int argc, char **argv) {
   (void)argc; (void)argv;
 
   signal(SIGINT, sigintHandler);
   signal(SIGPIPE, SIG_IGN);   // a client vanishing mid-send must not kill the server
 
   //////////////////////////////////////////////////////
   // create the default room for all clients to join when
   // initially connecting
   //////////////////////////////////////////////////////
   rooms = createRoom(rooms, DEFAULT_ROOM);
 
   // Open server socket
   chat_serv_sock_fd = get_server_socket();
 
   // step 3: get ready to accept connections
   if (start_server(chat_serv_sock_fd, BACKLOG) == -1) {
      printf("start server error\n");
      exit(1);
   }
 
   printf("Server Launched! Listening on PORT: %d\n", PORT);
 
   // Client threads are started with SIGINT blocked, so Ctrl-C is always
   // handled by this main thread, which never holds the data-structure locks.
   sigset_t sigint_set, old_set;
   sigemptyset(&sigint_set);
   sigaddset(&sigint_set, SIGINT);
 
   //Main execution loop
   while (1) {
      //Accept a connection, start a thread
      int new_client = accept_client(chat_serv_sock_fd);
      if (new_client != -1) {
         // give each thread its own copy of the socket number
         int *client_ptr = malloc(sizeof(int));
         if (client_ptr == NULL) {
            close(new_client);
            continue;
         }
         *client_ptr = new_client;
 
         pthread_t new_client_thread;
         pthread_sigmask(SIG_BLOCK, &sigint_set, &old_set);
         if (pthread_create(&new_client_thread, NULL, client_receive, client_ptr) != 0) {
            perror("pthread_create");
            free(client_ptr);
            close(new_client);
         }
         pthread_sigmask(SIG_SETMASK, &old_set, NULL);
      }
   }
 
   close(chat_serv_sock_fd);
}
 

int get_server_socket(void) {
    int opt = TRUE;   
    int master_socket;
    struct sockaddr_in address; 
    
    //create a master socket  
    if( (master_socket = socket(AF_INET , SOCK_STREAM , 0)) == 0)   
    {   
        perror("socket failed");   
        exit(EXIT_FAILURE);   
    }   
     
    //set master socket to allow multiple connections ,  
    //this is just a good habit, it will work without this  
    if( setsockopt(master_socket, SOL_SOCKET, SO_REUSEADDR, (char *)&opt,  
          sizeof(opt)) < 0 )   
    {   
        perror("setsockopt");   
        exit(EXIT_FAILURE);   
    }   
     
    //type of socket created  
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;   
    address.sin_addr.s_addr = INADDR_ANY;   
    address.sin_port = htons( PORT );   
         
    //bind the socket to localhost port 8888  
    if (bind(master_socket, (struct sockaddr *)&address, sizeof(address))<0)   
    {   
        perror("bind failed");   
        exit(EXIT_FAILURE);   
    }   

   return master_socket;
}


int start_server(int serv_socket, int backlog) {
   int status = 0;
   if ((status = listen(serv_socket, backlog)) == -1) {
      printf("socket listen error\n");
   }
   return status;
}


int accept_client(int serv_sock) {
   int reply_sock_fd = -1;
   socklen_t sin_size = sizeof(struct sockaddr_storage);
   struct sockaddr_storage client_addr;
   //char client_printable_addr[INET6_ADDRSTRLEN];

   // accept a connection request from a client
   // the returned file descriptor from accept will be used
   // to communicate with this client.
   if ((reply_sock_fd = accept(serv_sock,(struct sockaddr *)&client_addr, &sin_size)) == -1) {
      printf("socket accept error\n");
   }
   return reply_sock_fd;
}


/* Handle SIGINT (CTRL+C) */
void sigintHandler(int sig_num) {
   (void)sig_num;
   printf("\nSever shutting down (Ctrl-C).\n");


   writer_lock();

   printf("------ ClOSING ACTIVE USERS -------\n");

   const char *bye = "\n\n*** The server is shutting down. Goodbye! ***\n";
   for (struct node *u = head; u != NULL; u = u->next) {
    printf("closing %s (socket %d)\n", u->username, u->socket);
    send(u->socket, bye, strlen(bye), MSG_NOSIGNAL);
    shutdown(u->socket, SHUT_RDWR);
    close(u->socket);
   }
   freeUsers(head);
   head = NULL;
   freeRooms(rooms);
   rooms = NULL;
   freeDMs(dms);
   dms = NULL;

   close(chat_serv_sock_fd);
   printf("All users disconnected and memory freed.\n");
   exit(0);
}