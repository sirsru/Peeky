CC ?= cc
CFLAGS ?= -Wall -Wextra -std=gnu11 -I.
LDLIBS = -lm

SRCS = cssom.c layout.c paint.c render-tree.c tokenize.c tree.c
PROGS = $(SRCS:.c=)

all: $(PROGS)

OPT_ALL = -funroll-loops -fomit-frame-pointer -fno-plt \
	-fno-math-errno -fno-trapping-math -fno-signed-zeros \
	-fno-semantic-interposition -fsingle-precision-constant \
	-falign-functions -falign-loops -falign-jumps \
	-finline-functions -fpartial-inlining -fpeephole2 \
	-freorder-blocks -freorder-functions -fschedule-insns2 \
	-fstrict-aliasing -fthread-jumps -fcrossjumping \
	-foptimize-sibling-calls -fexpensive-optimizations \
	-fgcse-after-reload -ftree-pre -ftree-partial-pre \
	-fsplit-paths -fisolate-erroneous-paths-dereference \
	-fdevirtualize -fpredictive-commoning \
	-ftree-loop-distribution -ftree-loop-vectorize \
	-floop-interchange -floop-unroll-and-jam -fgraphite-identity \
	-fversion-loops-for-strides -fmodulo-sched \
	-fipa-pta -fipa-cp-clone -fipa-bit-cp -fipa-vrp -fipa-ra \
	-fipa-sra -fira-hoist-pressure -flto-partition=one
OPT1 = -Ofast -march=native -mtune=native -flto -fuse-linker-plugin $(OPT_ALL)
OPT2 = -Ofast -march=native -mtune=native -flto -funroll-loops \
	-fomit-frame-pointer -fno-plt -fno-math-errno \
	-fno-trapping-math -finline-functions -fpartial-inlining \
	-fsplit-paths -fpeephole2 -freorder-blocks -fschedule-insns2
OPT3 = -Ofast -march=native -mtune=native -flto
OPT4 = -O3 -march=native -mtune=native -flto
OPT5 = -O3 -flto

%: %.c
	@if $(CC) $(CFLAGS) $(OPT1) $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier1 (everything)"; \
	elif $(CC) $(CFLAGS) $(OPT2) $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier2"; \
	elif $(CC) $(CFLAGS) $(OPT3) $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier3 (-Ofast native)"; \
	elif $(CC) $(CFLAGS) $(OPT4) $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier4 (-O3 native)"; \
	elif $(CC) $(CFLAGS) $(OPT5) $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier5 (-O3)"; \
	elif $(CC) $(CFLAGS) -O3 $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier6 (-O3)"; \
	elif $(CC) $(CFLAGS) -O2 $< -o $@.tmp $(LDLIBS) 2>/dev/null; then mv $@.tmp $@; echo "  $<: tier7 (-O2)"; \
	else $(CC) $(CFLAGS) -O0 $< -o $@.tmp $(LDLIBS) && mv $@.tmp $@ && echo "  $<: tier8 (-O0)"; fi

layout: layout.h
paint: stb_image.h

clean:
	rm -f $(PROGS) *.tmp

.PHONY: all clean
