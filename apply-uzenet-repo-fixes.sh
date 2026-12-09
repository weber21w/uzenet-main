#!/usr/bin/env bash
set -euo pipefail

REPO="$(cd "$(dirname "$0")" && pwd)"

python3 - <<'PY'
import os, re, subprocess, sys

repo = os.getcwd()

def write(path, content):
    abspath = os.path.join(repo, path)
    os.makedirs(os.path.dirname(abspath), exist_ok=True)
    with open(abspath, "w", newline="\n") as f:
        f.write(content)

# --- 1) Remove junk directories created by a bad paste ---
for junk in ["$(dirname $out)", "-p"]:
    p = os.path.join(repo, junk)
    if os.path.isdir(p):
        # safe delete
        import shutil
        shutil.rmtree(p)

# --- 2) Fix uzenet-tunnel header (was corrupted) ---
write("uzenet-tunnel/uzenet-tunnel.h", """\
#ifndef UZENET_TUNNEL_H
#define UZENET_TUNNEL_H

#include <stdint.h>
#include <stddef.h>

/*
 Uzenet framed tunnel

 Frame format (wire):
   u8   type
   u8   flags
   u16  length_be   (payload bytes, 0..UTUN_MAX_PAYLOAD)
   u8   payload[length]

 The TunnelFrame struct stores length in host-endian.
*/

#define UTUN_MAX_PAYLOAD\t256

#define UTUN_TYPE_LOGIN\t\t0x01
#define UTUN_TYPE_DATA\t\t0x02
#define UTUN_TYPE_PING\t\t0x03
#define UTUN_TYPE_PONG\t\t0x04

/* Compatibility layer (older services used TUNNEL_TYPE_* and Read/WriteTunnelFramed) */
#define TUNNEL_TYPE_LOGIN\tUTUN_TYPE_LOGIN
#define TUNNEL_TYPE_DATA\tUTUN_TYPE_DATA
#define TUNNEL_TYPE_PING\tUTUN_TYPE_PING
#define TUNNEL_TYPE_PONG\tUTUN_TYPE_PONG

typedef struct{
\tuint8_t\t\ttype;
\tuint8_t\t\tflags;
\tuint16_t\tlength; /* host-endian */
\tuint8_t\t\tdata[UTUN_MAX_PAYLOAD];
} TunnelFrame;

int utun_read_full(int fd, void *buf, size_t len);
int utun_write_full(int fd, const void *buf, size_t len);

int utun_read_frame(int fd, TunnelFrame *fr);
int utun_write_frame(int fd, const TunnelFrame *fr);

/* Legacy wrappers */
static inline int ReadTunnelFramed(int fd, TunnelFrame *fr){
\treturn utun_read_frame(fd, fr);
}

static inline int WriteTunnelFramed(int fd, const TunnelFrame *fr){
\treturn utun_write_frame(fd, fr);
}

#endif
""")

# --- 3) Identity Makefile: include third_party/uthash + check ---
write("uzenet-identity/Makefile", """\
CC := gcc
CFLAGS := -O2 -Wall -Wextra -pthread -I../third_party/uthash
LDLIBS := -lcrypto

TARGET := uzenet-identity-server
SRCS := uzenet-identity-server.c

.PHONY: all clean install remove status third_party

all: third_party $(TARGET)

third_party:
\t@test -f ../third_party/uthash/uthash.h || { \\
\t\techo "Missing third_party/uthash/uthash.h"; \\
\t\techo "Run: ./third_party/fetch-third-party.sh"; \\
\t\texit 1; \\
\t}

$(TARGET): $(SRCS)
\t$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

clean:
\trm -f $(TARGET)

install: all
\t@chmod +x install-uzenet-identity.sh
\t@sudo ./install-uzenet-identity.sh

remove:
\t@chmod +x remove-uzenet-identity.sh
\t@sudo ./remove-uzenet-identity.sh

status:
\t@chmod +x status-uzenet-identity.sh
\t@./status-uzenet-identity.sh
""")

# --- 4) Zipstream Makefile: use third_party/miniz ---
write("uzenet-zipstream/Makefile", """\
CC := gcc
CFLAGS := -Wall -Wextra -O2 -pthread -I../uzenet-tunnel -I../third_party/miniz
LDLIBS := -lcurl

TARGET := uzenet-zipstream-server
SRCS := uzenet-zipstream-server.c \\
\t../uzenet-tunnel/uzenet-tunnel.c \\
\t../third_party/miniz/miniz.c

.PHONY: all clean install remove uninstall status third_party

all: third_party $(TARGET)

third_party:
\t@test -f ../third_party/miniz/miniz.h || { \\
\t\techo "Missing third_party/miniz/miniz.h"; \\
\t\techo "Run: ./third_party/fetch-third-party.sh"; \\
\t\texit 1; \\
\t}

$(TARGET): $(SRCS)
\t$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDLIBS)

install: all
\t@chmod +x install-uzenet-zipstream.sh
\t@sudo ./install-uzenet-zipstream.sh

remove: uninstall

uninstall:
\t@chmod +x remove-uzenet-zipstream.sh
\t@sudo ./remove-uzenet-zipstream.sh

status:
\t@chmod +x status-uzenet-zipstream.sh
\t@./status-uzenet-zipstream.sh

clean:
\trm -f $(TARGET)
""")

# --- 5) Make install/remove/status consistent for the services that were missing it ---
write("uzenet-radio/Makefile", """\
CC := gcc
PKG_CONFIG := pkg-config

FFMPEG_PKGS := libavformat libavcodec libswresample libavutil
CFLAGS   := -Wall -Wextra -O2 $(shell $(PKG_CONFIG) --cflags $(FFMPEG_PKGS))
LDFLAGS  := -pthread $(shell $(PKG_CONFIG) --libs $(FFMPEG_PKGS))

SRC      := uzenet-radio-server.c
TARGET   := uzenet-radio-server

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRC)
\t$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

install: all
\t@chmod +x install-uzenet-radio.sh
\t@sudo ./install-uzenet-radio.sh

remove: uninstall

uninstall:
\t@chmod +x remove-uzenet-radio.sh
\t@sudo ./remove-uzenet-radio.sh

status:
\t@chmod +x status-uzenet-radio.sh
\t@./status-uzenet-radio.sh

clean:
\trm -f $(TARGET)
""")

write("uzenet-lichess/Makefile", """\
# Makefile for uzenet-lichess

PROJECT\t := uzenet-lichess
CC\t ?= gcc

CFLAGS\t ?= -O2 -g -Wall -Wextra -pthread
CPPFLAGS ?=
LDFLAGS\t ?=
LDLIBS\t ?= -lcurl -pthread

SRCS\t := uzenet-lichess.c
HDRS\t := uzenet-lichess.h

.PHONY: all clean install remove uninstall status

all: $(PROJECT)

$(PROJECT): $(SRCS) $(HDRS)
\t$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

install: all
\t@chmod +x install-uzenet-lichess.sh
\t@sudo ./install-uzenet-lichess.sh

remove: uninstall

uninstall:
\t@chmod +x remove-uzenet-lichess.sh
\t@sudo ./remove-uzenet-lichess.sh

status:
\t@chmod +x status-uzenet-lichess.sh
\t@./status-uzenet-lichess.sh

clean:
\trm -f $(PROJECT) *.o
""")

write("uzenet-uzespy/Makefile", """\
# Makefile for uzenet-uzespy sidecar

CC ?= gcc

TARGET := uzenet-uzespy
SRCS := uzenet-uzespy.c

CFLAGS ?= -O2 -Wall -Wextra -std=c11
CFLAGS += -I../uzenet-room

LDFLAGS ?=
LDLIBS ?=

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRCS)
\t$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS) $(LDLIBS)

install: all
\t@chmod +x install-uzenet-uzespy.sh
\t@sudo ./install-uzenet-uzespy.sh

remove: uninstall

uninstall:
\t@chmod +x remove-uzenet-uzespy.sh
\t@sudo ./remove-uzenet-uzespy.sh

status:
\t@chmod +x status-uzenet-uzespy.sh
\t@./status-uzenet-uzespy.sh

clean:
\trm -f $(TARGET)
""")

# uzenet-video: Makefile uses pkg-config and header loses globals
write("uzenet-video/Makefile", """\
CC := gcc
PKG_CONFIG := pkg-config

FFMPEG_PKGS := libavformat libavcodec libavutil libswscale libswresample
CFLAGS  := -Wall -Wextra -O2 -pthread $(shell $(PKG_CONFIG) --cflags $(FFMPEG_PKGS))
LDFLAGS := -pthread $(shell $(PKG_CONFIG) --libs $(FFMPEG_PKGS)) -lm

TARGET := uzenet-video
SRCS := uzenet-video.c

.PHONY: all clean install remove uninstall status

all: $(TARGET)

$(TARGET): $(SRCS)
\t$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDFLAGS)

install: all
\t@chmod +x install-uzenet-video.sh
\t@sudo ./install-uzenet-video.sh

remove: uninstall

uninstall:
\t@chmod +x remove-uzenet-video.sh
\t@sudo ./remove-uzenet-video.sh

status:
\t@chmod +x status-uzenet-video.sh
\t@./status-uzenet-video.sh

clean:
\trm -f $(TARGET)
""")

write("uzenet-video/uzenet-video.h", """\
#ifndef UZENET_VIDEO_H
#define UZENET_VIDEO_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/channel_layout.h>
#include <libavutil/samplefmt.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>

typedef uint8_t\t\tu8;
typedef int8_t\t\ts8;
typedef uint16_t\tu16;
typedef int16_t\t\ts16;
typedef uint32_t\tu32;
typedef int32_t\t\ts32;

#define PORT\t12345
#define MAX_CLIENTS\t8
#define MAX_URL_LEN\t1024

#define UZENET_VIDEO_WIDTH\t\t256
#define UZENET_VIDEO_HEIGHT\t\t144
#define UZENET_VIDEO_TILE_SIZE\t\t8
#define UZENET_VIDEO_TILE_BYTES\t8
#define UZENET_VIDEO_CHUNKS\t\t((UZENET_VIDEO_WIDTH / UZENET_VIDEO_TILE_SIZE) * (UZENET_VIDEO_HEIGHT / UZENET_VIDEO_TILE_SIZE))
#define UZENET_VIDEO_BITMAP_LEN\t(UZENET_VIDEO_CHUNKS / 8)

#define UZENET_VIDEO_ADPCM_SAMPLES\t262
#define UZENET_VIDEO_ADPCM_BITS\t(UZENET_VIDEO_ADPCM_SAMPLES)
#define UZENET_VIDEO_ADPCM_BYTES\t((UZENET_VIDEO_ADPCM_BITS + 7) / 8)
#define UZENET_VIDEO_ADPCM_MAGIC_MASK\t0x03
#define UZENET_VIDEO_ADPCM_MAGIC_VAL\t0x02

#define UZENET_VIDEO_FRAME_HEADER_LEN\t(UZENET_VIDEO_ADPCM_BYTES + UZENET_VIDEO_BITMAP_LEN)
#define UZENET_VIDEO_MAX_TILEDATA_LEN\t(UZENET_VIDEO_CHUNKS * UZENET_VIDEO_TILE_BYTES)
#define UZENET_VIDEO_MAX_FRAME_LEN\t(UZENET_VIDEO_FRAME_HEADER_LEN + UZENET_VIDEO_MAX_TILEDATA_LEN)

#define UZENET_VIDEO_CMD_URL\t\"URL\"
#define UZENET_VIDEO_CMD_MAX\t\"MAX\"
#define UZENET_VIDEO_FPS\t\t60
#define UZENET_VIDEO_AUDIO_HZ\t16000

#endif
""")

# Ensure uzenet-video.c has the globals after include
vc = os.path.join(repo, "uzenet-video", "uzenet-video.c")
if os.path.exists(vc):
    data = open(vc, "r", encoding="utf-8", errors="ignore").read()
    if "static pthread_mutex_t stdout_lock" not in data:
        data = re.sub(r'#include "uzenet-video\.h"\s*\n',
                      '#include "uzenet-video.h"\n\n'
                      'static pthread_mutex_t stdout_lock = PTHREAD_MUTEX_INITIALIZER;\n'
                      'static int server_fd = -1;\n'
                      'static volatile int stop_requested = 0;\n\n',
                      data, count=1)
        open(vc, "w", newline="\n").write(data)

# --- 6) Root Makefile additions + fixlf helper ---
write("fix-line-endings.sh", """\
#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

PATTERNS=(
\t"Makefile"
\t"*.mk"
\t"*.sh"
\t"*.c"
\t"*.h"
\t"*.md"
\t"*.txt"
\t"*.conf"
\t"*.service"
\t"*.json"
\t"*.html"
\t"*.css"
\t"*.js"
\t"*.py"
\t"*.yml"
\t"*.yaml"
)

FILES=()
for pat in "${PATTERNS[@]}"; do
\twhile IFS= read -r -d '' f; do
\t\tFILES+=("$f")
\tdone < <(find . -path "./.git" -prune -o -type f -name "$pat" -print0)
done

CHANGED=0
for f in "${FILES[@]}"; do
\tif ! grep -q $'\\r' "$f"; then
\t\tcontinue
\tfi
\tperl -pi -e 's/\\r\\n/\\n/g; s/\\r/\\n/g' "$f"
\tCHANGED=$((CHANGED+1))
done

echo "Converted CRLF->LF in $CHANGED file(s)."
""")

# Root Makefile (adds help/deps/third_party/fixlf)
write("Makefile", """\
# Root Makefile for uzenet-master
#
# Usage:
#\tmake help
#\tmake deps
#\tmake third_party
#\tmake all
#\tmake install
#\tmake remove
#\tmake status
#\tmake clean

SUBDIRS_DEFAULT := $(patsubst %/,%,$(sort $(dir $(wildcard uzenet-*/))))
SUBDIRS ?= $(SUBDIRS_DEFAULT)
CONTINUE ?= 0

.PHONY: help dirs deps third_party fixlf all clean install remove status

help:
\t@echo "Targets:"; \\
\techo "  make deps          - install apt deps (sudo)"; \\
\techo "  make third_party   - fetch vendored deps (uthash/miniz)"; \\
\techo "  make fixlf         - convert CRLF -> LF in repo text files"; \\
\techo "  make all           - build everything"; \\
\techo "  make install       - install all services (sudo)"; \\
\techo "  make remove        - remove/uninstall all services (sudo)"; \\
\techo "  make status        - show status for all services"; \\
\techo "  make clean         - clean all"; \\
\techo ""; \\
\techo "Vars:"; \\
\techo "  SUBDIRS=...        - restrict to specific dirs"; \\
\techo "  CONTINUE=1         - keep going on errors";

dirs:
\t@echo "$(SUBDIRS)"

deps:
\t@./install-dependencies.sh

third_party:
\t@./third_party/fetch-third-party.sh

fixlf:
\t@./fix-line-endings.sh

all:
\t@set -e; \\
\tfor d in $(SUBDIRS); do \\
\t\tif [ -f "$$d/Makefile" ]; then \\
\t\t\techo "[root] $$d: all"; \\
\t\t\tif [ "$(CONTINUE)" = "1" ]; then \\
\t\t\t\t$(MAKE) -C "$$d" --no-print-directory all || echo "[root] $$d: all failed"; \\
\t\t\telse \\
\t\t\t\t$(MAKE) -C "$$d" --no-print-directory all; \\
\t\t\tfi; \\
\t\tfi; \\
\tdone

clean:
\t@set -e; \\
\tfor d in $(SUBDIRS); do \\
\t\tif [ -f "$$d/Makefile" ]; then \\
\t\t\techo "[root] $$d: clean"; \\
\t\t\t$(MAKE) -C "$$d" --no-print-directory clean || true; \\
\t\tfi; \\
\tdone

install:
\t@set -e; \\
\tfor d in $(SUBDIRS); do \\
\t\techo "[root] $$d: install"; \\
\t\t$(MAKE) -C "$$d" --no-print-directory install || true; \\
\tdone

remove:
\t@set -e; \\
\tfor d in $(SUBDIRS); do \\
\t\techo "[root] $$d: remove"; \\
\t\t$(MAKE) -C "$$d" --no-print-directory remove || $(MAKE) -C "$$d" --no-print-directory uninstall || true; \\
\tdone

status:
\t@set -e; \\
\tfor d in $(SUBDIRS); do \\
\t\techo "[root] $$d: status"; \\
\t\t$(MAKE) -C "$$d" --no-print-directory status || true; \\
\tdone
""")

# --- 7) Fix install-dependencies sudo recursion ---
dep = os.path.join(repo, "install-dependencies.sh")
if os.path.exists(dep):
    s = open(dep, "r", encoding="utf-8", errors="ignore").read()
    s = re.sub(r'exec sudo bash "\$0".*"\$@"', r'exec sudo bash "$0" "$@"', s)
    # optionally ensure libswscale-dev is in UZENET_DEV_DEPS
    if "UZENET_DEV_DEPS" in s and "libswscale-dev" not in s:
        s = s.replace("libswresample-dev\n\n\tlibssl-dev", "libswresample-dev\n\tlibswscale-dev\n\n\tlibssl-dev")
    open(dep, "w", newline="\n").write(s)

# --- 8) Make fix-line-endings executable and run it (normalizes CRLF) ---
os.chmod(os.path.join(repo, "fix-line-endings.sh"), 0o755)
subprocess.run([os.path.join(repo, "fix-line-endings.sh")], check=False)

# --- 9) Remove any ELF binaries that were accidentally checked-in ---
try:
    out = subprocess.check_output(["bash","-lc", "find uzenet-* -maxdepth 1 -type f -print0 | xargs -0 file | grep -F 'ELF' || true"], cwd=repo)
    for line in out.decode().splitlines():
        path = line.split(":",1)[0]
        try:
            os.remove(os.path.join(repo, path))
        except FileNotFoundError:
            pass
except Exception:
    pass

print("ok: repo fixes applied")
PY

echo "Done. Next:"
echo "  make fixlf"
echo "  make third_party"
echo "  make deps"
echo "  make all"
