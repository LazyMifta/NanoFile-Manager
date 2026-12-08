# NanoFile Manager - build with:  make
CC      = gcc
CFLAGS  = -std=gnu11 -Wall -Wextra -g
SRC     = $(wildcard src/*.c)
OBJ     = $(SRC:.c=.o)
HEADERS = $(wildcard src/*.h)

nanofile: $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

src/%.o: src/%.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

# Extra-strict build used while developing (finds memory mistakes)
asan: $(SRC) $(HEADERS)
	$(CC) -std=gnu11 -Wall -Wextra -g -fsanitize=address,undefined -fno-omit-frame-pointer -o nanofile-asan $(SRC)

test: nanofile
	bash tests/run_tests.sh

clean:
	rm -f nanofile nanofile-asan src/*.o

.PHONY: test clean asan
