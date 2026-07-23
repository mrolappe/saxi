CC      = cc
CFLAGS  = -std=c89 -Wall -Wextra -pedantic
SRC     = main.c stfile.c header.c reloc.c symbols.c compiler.c report.c
OBJ     = $(SRC:.c=.o)

saxi: $(OBJ)
	$(CC) $(CFLAGS) -o saxi $(OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

test: test_saxi.c stfile.c header.c reloc.c symbols.c compiler.c report.c
	$(CC) $(CFLAGS) -o test_saxi test_saxi.c stfile.c header.c reloc.c symbols.c compiler.c report.c
	./test_saxi

clean:
	rm -f saxi test_saxi *.o

.PHONY: test clean
