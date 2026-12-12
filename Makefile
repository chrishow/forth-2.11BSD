CC = cc
CFLAGS = -O
PROGRAMS = forth testforth

all: forth

forth: forth.c
	$(CC) $(CFLAGS) -o forth forth.c

testforth: test.c
	$(CC) $(CFLAGS) -o testforth test.c

test: forth testforth
	./testforth ./forth

clean:
	rm -f $(PROGRAMS) *.o

.PHONY: all test clean


