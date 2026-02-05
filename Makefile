CC ?= cc
CFLAGS ?= -Wall -Wextra -Wpedantic -O2 -g
LDFLAGS ?=
LDLIBS ?=

SERVER_BIN = server
CLIENT_BIN = client

all: $(SERVER_BIN) $(CLIENT_BIN)

$(SERVER_BIN): src/server.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< -lpthread $(LDLIBS)

$(CLIENT_BIN): src/client.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

clean:
	rm -f $(SERVER_BIN) $(CLIENT_BIN)

.PHONY: all clean

