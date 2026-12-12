CC ?= gcc
CFLAGS ?= -O2 -Wall -Wextra
GTK_CFLAGS ?= $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS ?= $(shell pkg-config --libs gtk+-3.0)

.PHONY: all clean
all: server client

server: server.c common.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ server.c

client: client.c common.h messenger_view.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(GTK_CFLAGS) -pthread $(LDFLAGS) -o $@ client.c $(GTK_LIBS)

clean:
	rm -f server client
