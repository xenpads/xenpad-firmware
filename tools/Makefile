# Host-side probes for XenPad (macOS, system frameworks only).
#   make          — build all of them
#   make clean

CC      = clang
CFLAGS  = -O1 -Wall -Wextra
LDFLAGS = -framework IOKit -framework CoreFoundation

BINS = xenprobe xenlisten xencmd

all: $(BINS)

%: %.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

clean:
	rm -f $(BINS)

.PHONY: all clean
