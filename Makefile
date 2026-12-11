CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -Wpedantic -O2 -D_FILE_OFFSET_BITS=64
OBJ = main.o disco.o inodos.o comandos.o

all: vfs

vfs: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

main.o: main.c vfs.h
	$(CC) $(CFLAGS) -c main.c

disco.o: disco.c vfs.h vfs_internal.h
	$(CC) $(CFLAGS) -c disco.c

inodos.o: inodos.c vfs.h vfs_internal.h
	$(CC) $(CFLAGS) -c inodos.c

comandos.o: comandos.c vfs.h vfs_internal.h
	$(CC) $(CFLAGS) -c comandos.c

clean:
	rm -f $(OBJ) vfs

.PHONY: all clean
