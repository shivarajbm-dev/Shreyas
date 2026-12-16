# Hostel Connect - backend build
#
# Default target builds ./server (the C web server + REST API).
# `make test` builds and runs the db unit test (owned by the db task).

CC      = gcc
CFLAGS  = -W -Wall
SERVER_LIBS = -lsqlite3 -lpthread

.PHONY: all test clean

all: server

server: main.c mongoose.c db.c auth.c
	$(CC) $(CFLAGS) -o server main.c mongoose.c db.c auth.c $(SERVER_LIBS)

test: test_db.c db.c
	$(CC) $(CFLAGS) -o test_db test_db.c db.c -lsqlite3 && ./test_db

clean:
	rm -f server test_db *.o *.db
