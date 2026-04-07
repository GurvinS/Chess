CC = gcc
CFLAGS = -Wall -Wextra -std=c99

chess: chess.c
	$(CC) $(CFLAGS) -o chess chess.c

clean:
	rm -f chess

.PHONY: clean
