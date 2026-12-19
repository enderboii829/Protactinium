CC        = gcc
CFLAGS    = -std=c17 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Wpedantic -O2 -g
CURL_LIBS = $(shell pkg-config --libs libcurl)
HEADERS   = $(wildcard src/*.h)

TH_OBJS = src/main.o src/update.o src/deps.o src/enter.o src/build.o src/install.o src/util.o src/exec.o src/fetch.o src/recipe.o src/sha256.o

all: th thsum thfetch threcipe

th: $(TH_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(CURL_LIBS)

thsum: src/thsum.o src/sha256.o
	$(CC) $(CFLAGS) -o $@ $^

thfetch: src/thfetch.o src/fetch.o src/sha256.o
	$(CC) $(CFLAGS) -o $@ $^ $(CURL_LIBS)

threcipe: src/threcipe.o src/recipe.o
	$(CC) $(CFLAGS) -o $@ $^

src/%.o: src/%.c $(HEADERS)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f th thsum thfetch threcipe blocktest src/*.o

.PHONY: all clean
