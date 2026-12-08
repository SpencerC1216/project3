#include <stdarg.h>
#include "server.h"

/////////////////////////////////////////////////////////////
// Readers-writers lock (first readers-writers solution)
//
//  - Any number of readers may hold the data at once.
//  - A writer needs exclusive access (no readers, no other writer).
//  - `mutex` protects numReaders; `rw_lock` is held by a writer,
//    or by the group of readers (first reader locks, last reader unlocks).
/////////////////////////////////////////////////////////////

void reader_lock(void) {
   pthread_mutex_lock(&mutex);
   numReaders++;
   if (numReaders == 1)
      pthread_mutex_lock(&rw_lock);   // first reader locks out writers
   pthread_mutex_unlock(&mutex);
}

void reader_unlock(void) {
   pthread_mutex_lock(&mutex);
   numReaders--;
   if (numReaders == 0)
      pthread_mutex_unlock(&rw_lock); // last reader lets writers in
   pthread_mutex_unlock(&mutex);
}

void writer_lock(void) {
   pthread_mutex_lock(&rw_lock);
}

void writer_unlock(void) {
   pthread_mutex_unlock(&rw_lock);
}

/////////////////////////////////////////////////////////////
// Helpers
/////////////////////////////////////////////////////////////

char *trimwhitespace(char *str)
{
  char *end;

  // Trim leading space
  while (isspace((unsigned char)*str)) str++;

  if (*str == 0)  // All spaces?
    return str;

  // Trim trailing space
  end = str + strlen(str) - 1;
  while (end > str && isspace((unsigned char)*end)) end--;

  // Write new null terminator character
  end[1] = '\0';

  return str;
}

static void send_str(int sock, const char *s) {
   send(sock, s, strlen(s), MSG_NOSIGNAL);
}

// Send a reply followed by the prompt.
static void reply(int sock, const char *fmt, ...) {
   char out[MAXBUFF];
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(out, sizeof(out) - 8, fmt, ap);
   va_end(ap);
   strcat(out, "\nchat>");
   send_str(sock, out);
}

// Append formatted text to buf without overflowing it.
static void appendf(char *buf, size_t size, const char *fmt, ...) {
   size_t len = strlen(buf);
   if (len + 1 >= size)
      return;
   va_list ap;
   va_start(ap, fmt);
   vsnprintf(buf + len, size - len, fmt, ap);
   va_end(ap);
}

static int valid_name(const char *name) {
   size_t n = strlen(name);
   return n > 0 && n < NAME_LEN;
}

// Remove the user from every room, every DM and the user list.
static void remove_client(int client) {
   writer_lock();
   removeFromAllRooms(rooms, client);
   dms = removeAllDMs(dms, client);
   head = removeU(head, client);
   writer_unlock();
}

/////////////////////////////////////////////////////////////
// Command handling. Returns 1 when the client should be
// disconnected, 0 otherwise.
/////////////////////////////////////////////////////////////

static int handle_line(int client, char *line) {
   char cmd[MAXBUFF];
   char *arguments[80];
   char *saveptr;
   int i = 0;

   line = trimwhitespace(line);
   if (*line == '\0') {          // empty line: just show the prompt again
      send_str(client, "chat>");
      return 0;
   }

   // 1. Tokenize the input (split it on whitespace)
   strcpy(cmd, line);
   arguments[i] = strtok_r(cmd, delimiters, &saveptr);
   while (arguments[i] != NULL && i < 79)
      arguments[++i] = strtok_r(NULL, delimiters, &saveptr);
   arguments[79] = NULL;

   // Arg[0] = command
   // Arg[1] = user or room
   char *arg1 = arguments[1];

   // 2. Execute command
   if (strcmp(arguments[0], "create") == 0)
   {
      if (arg1 == NULL || !valid_name(arg1)) {
         reply(client, "Usage: create <room>  (1-%d characters)", NAME_LEN - 1);
         return 0;
      }
      printf("create room: %s\n", arg1);

      writer_lock();
      int exists = findRoom(rooms, arg1) != NULL;
      if (!exists)
         rooms = createRoom(rooms, arg1);
      writer_unlock();

      if (exists) reply(client, "Room '%s' already exists.", arg1);
      else        reply(client, "Room '%s' created.", arg1);
   }
   else if (strcmp(arguments[0], "join") == 0)
   {
      if (arg1 == NULL) { reply(client, "Usage: join <room>"); return 0; }
      printf("join room: %s\n", arg1);

      int result;   // -1 no such room, 0 already in, 1 joined
      writer_lock();
      struct room *r = findRoom(rooms, arg1);
      struct node *me = findUBySocket(head, client);
      result = (r == NULL || me == NULL) ? -1 : addToRoom(r, client, me->username);
      writer_unlock();

      if (result == -1)     reply(client, "Room '%s' does not exist.", arg1);
      else if (result == 0) reply(client, "You are already in room '%s'.", arg1);
      else                  reply(client, "Joined room '%s'.", arg1);
   }
   else if (strcmp(arguments[0], "leave") == 0)
   {
      if (arg1 == NULL) { reply(client, "Usage: leave <room>"); return 0; }
      printf("leave room: %s\n", arg1);

      int result;   // -1 no such room, 0 not in it, 1 left
      writer_lock();
      struct room *r = findRoom(rooms, arg1);
      result = (r == NULL) ? -1 : removeFromRoom(r, client);
      writer_unlock();

      if (result == -1)     reply(client, "Room '%s' does not exist.", arg1);
      else if (result == 0) reply(client, "You are not in room '%s'.", arg1);
      else                  reply(client, "Left room '%s'.", arg1);
   }
   else if (strcmp(arguments[0], "connect") == 0)
   {
      if (arg1 == NULL) { reply(client, "Usage: connect <user>"); return 0; }
      printf("connect to user: %s\n", arg1);

      int result;   // -1 no such user, -2 yourself, 0 already, 1 connected
      writer_lock();
      struct node *target = findU(head, arg1);
      if (target == NULL)                       result = -1;
      else if (target->socket == client)        result = -2;
      else if (dmExists(dms, client, target->socket)) result = 0;
      else { dms = addDM(dms, client, target->socket); result = 1; }
      writer_unlock();

      if (result == -1)      reply(client, "User '%s' not found.", arg1);
      else if (result == -2) reply(client, "You cannot connect to yourself.");
      else if (result == 0)  reply(client, "You are already connected to '%s'.", arg1);
      else                   reply(client, "Connected to '%s'.", arg1);
   }
   else if (strcmp(arguments[0], "disconnect") == 0)
   {
      if (arg1 == NULL) { reply(client, "Usage: disconnect <user>"); return 0; }
      printf("disconnect from user: %s\n", arg1);

      int result;   // -1 no such user, 0 not connected, 1 disconnected
      writer_lock();
      struct node *target = findU(head, arg1);
      if (target == NULL) result = -1;
      else if (!dmExists(dms, client, target->socket)) result = 0;
      else { dms = removeDM(dms, client, target->socket); result = 1; }
      writer_unlock();

      if (result == -1)     reply(client, "User '%s' not found.", arg1);
      else if (result == 0) reply(client, "You are not connected to '%s'.", arg1);
      else                  reply(client, "Disconnected from '%s'.", arg1);
   }
   else if (strcmp(arguments[0], "rooms") == 0)
   {
      printf("List all the rooms\n");
      char out[MAXBUFF] = "Rooms:\n";

      reader_lock();
      for (struct room *r = rooms; r != NULL; r = r->next) {
         appendf(out, sizeof(out), "  %s%s:", r->name, isMember(r, client) ? " *" : "");
         for (struct node *m = r->members; m != NULL; m = m->next)
            appendf(out, sizeof(out), " %s", m->username);
         appendf(out, sizeof(out), "\n");
      }
      reader_unlock();

      appendf(out, sizeof(out), "(* = rooms you are in)");
      reply(client, "%s", out);
   }
   else if (strcmp(arguments[0], "users") == 0)
   {
      printf("List all the users\n");
      char out[MAXBUFF] = "Users online:\n";

      reader_lock();
      for (struct node *u = head; u != NULL; u = u->next) {
         appendf(out, sizeof(out), "  %s", u->username);
         if (u->socket == client)
            appendf(out, sizeof(out), " (you)");
         else if (dmExists(dms, client, u->socket))
            appendf(out, sizeof(out), " (DM)");
         appendf(out, sizeof(out), "\n");
      }
      reader_unlock();

      reply(client, "%s", out);
   }
   else if (strcmp(arguments[0], "login") == 0)
   {
      if (arg1 == NULL || !valid_name(arg1)) {
         reply(client, "Usage: login <username>  (1-%d characters)", NAME_LEN - 1);
         return 0;
      }
      printf("login: %s\n", arg1);

      // rename their guestID to username; rooms are updated by renameUser,
      // DMs are stored by socket so they follow automatically
      int taken;
      writer_lock();
      struct node *other = findU(head, arg1);
      taken = (other != NULL && other->socket != client);
      if (!taken)
         renameUser(head, rooms, client, arg1);
      writer_unlock();

      if (taken) reply(client, "Username '%s' is already taken.", arg1);
      else       reply(client, "Logged in as '%s'.", arg1);
   }
   else if (strcmp(arguments[0], "help") == 0)
   {
      reply(client,
         "login <username> - \"login with username\"\n"
         "create <room> - \"create a room\"\n"
         "join <room> - \"join a room\"\n"
         "leave <room> - \"leave a room\"\n"
         "users - \"list all users\"\n"
         "rooms - \"list all rooms\"\n"
         "connect <user> - \"connect to user (DM)\"\n"
         "disconnect <user> - \"disconnect from user\"\n"
         "exit / logout - \"exit chat\"");
   }
   else if (strcmp(arguments[0], "exit") == 0 || strcmp(arguments[0], "logout") == 0)
   {
      send_str(client, "Goodbye!\n");
      return 1;   // caller removes the user from everything and closes the socket
   }
   else
   {
      /////////////////////////////////////////////////////////////
      // 3. sending a message
      // Send "::[userfrom]> <message>" followed by the prompt to every
      // user who shares a room with the sender or has a DM with them.
      char out[MAXBUFF + NAME_LEN + 16];

      reader_lock();
      struct node *me = findUBySocket(head, client);
      snprintf(out, sizeof(out), "\n::%s> %s\nchat>", me ? me->username : "?", line);

      for (struct node *u = head; u != NULL; u = u->next) {
         if (u->socket == client)   // dont send to yourself
            continue;
         if (shareRoom(rooms, client, u->socket) || dmExists(dms, client, u->socket))
            send_str(u->socket, out);
      }
      reader_unlock();
   }

   return 0;
}

/*
 * Main thread for each client. Receives all messages and passes
 * each line to handle_line(). Receives a malloc'd pointer to the
 * socket the thread should listen on (freed here).
 */
void *client_receive(void *ptr) {
   int client = *(int *)ptr;   // socket
   free(ptr);
   pthread_detach(pthread_self());   // nobody joins client threads

   char username[NAME_LEN];
   char buffer[MAXBUFF];
   size_t pending = 0;     // bytes of an incomplete line carried over
   int done = 0;

   send_str(client, server_MOTD);   // Send Welcome Message of the Day.

   // Create the guest user and add them to the DEFAULT ROOM (i.e. Lobby)
   snprintf(username, sizeof(username), "guest%d", client);
   writer_lock();
   head = insertFirstU(head, client, username);
   addToRoom(findRoom(rooms, DEFAULT_ROOM), client, username);
   writer_unlock();
   printf("%s connected\n", username);

   while (!done) {
      ssize_t received = read(client, buffer + pending, MAXBUFF - 1 - pending);
      if (received <= 0)            // client closed the connection or error
         break;

      pending += received;
      buffer[pending] = '\0';

      // Handle each complete line (several commands can arrive in one read)
      char *start = buffer;
      char *nl;
      while (!done && (nl = strchr(start, '\n')) != NULL) {
         *nl = '\0';
         done = handle_line(client, start);
         start = nl + 1;
      }

      // Text left with no newline (e.g. a client that doesn't send one, or a
      // full buffer): treat the end of this read as the end of the line.
      if (!done && *start != '\0')
         done = handle_line(client, start);
      pending = 0;
   }

   // Remove the user from all rooms and direct connections, then close the socket.
   remove_client(client);
   close(client);
   printf("socket %d disconnected\n", client);
   return NULL;
}