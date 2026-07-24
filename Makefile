CC      = cc
CFLAGS  = -std=c89 -Wall -Wextra -pedantic
SRC     = main.c stfile.c header.c reloc.c symbols.c compiler.c report.c
# make DISASM=1: extended build, adds the disasm.c seam body + -DWITH_DISASM
# (HANDOFF.md sec 8). Default make stays exactly as before -- no disasm.c,
# no flag, strictly portable and dependency-free.
ifdef DISASM
CFLAGS += -DWITH_DISASM
SRC    += disasm.c
endif
OBJ     = $(SRC:.c=.o)

saxi: $(OBJ)
	$(CC) $(CFLAGS) -o saxi $(OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

TESTLIB = $(filter-out main.c,$(SRC))

test: test_saxi.c $(TESTLIB)
	$(CC) $(CFLAGS) -o test_saxi test_saxi.c $(TESTLIB)
	./test_saxi

clean:
	rm -f saxi test_saxi *.o

.PHONY: test clean
