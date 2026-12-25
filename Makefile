CC	:= cc
CFLAGS	:= -std=c99 -Os -Wall -Wextra -fwrapv

.PHONY: all

all: calc

.c.o:
	$(CC) -c $(CFLAGS) -o $@ $<

calc: calc.o
	$(CC) $(CFLAGS) -o calc calc.o
