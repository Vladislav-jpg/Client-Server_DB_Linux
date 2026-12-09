CC     = gcc
CFLAGS = -Wall -Wextra -std=c11 -D_POSIX_C_SOURCE=200809L -O2

all: server client

server: server.c db.c protocol.c db.h protocol.h
	$(CC) $(CFLAGS) -o $@ server.c db.c protocol.c

client: client.c protocol.c db.h protocol.h
	$(CC) $(CFLAGS) -o $@ client.c protocol.c

clean:
	rm -f server client *.db
