CC ?= gcc
AR ?= ar
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2
LIB := libuzenet-preferences.a
OBJ := uzenet-preferences.o
CLI := uzenet-pref
TEST := tests/test_preferences
PYTHON_SITE := $(shell python3 -c 'import sysconfig; print(sysconfig.get_paths()["purelib"])')

.PHONY: all test install remove uninstall status clean

all: $(LIB) $(CLI)

$(OBJ): uzenet-preferences.c uzenet-preferences.h
	$(CC) $(CFLAGS) -c -o $@ uzenet-preferences.c

$(LIB): $(OBJ)
	$(AR) rcs $@ $(OBJ)

$(CLI): uzenet-pref.c uzenet-preferences.c uzenet-preferences.h
	$(CC) $(CFLAGS) -o $@ uzenet-pref.c uzenet-preferences.c

$(TEST): tests/test_preferences.c uzenet-preferences.c uzenet-preferences.h
	$(CC) $(CFLAGS) -o $@ tests/test_preferences.c uzenet-preferences.c

test: $(TEST) $(CLI)
	./$(TEST)
	PYTHONPATH=. python3 tests/test_preferences_py.py

install: all
	@getent group uzenet-preferences >/dev/null 2>&1 || groupadd --system uzenet-preferences
	install -d -o root -g uzenet-preferences -m 2770 /var/lib/uzenet/preferences
	install -Dm 0755 $(CLI) /usr/local/bin/$(CLI)
	install -Dm 0644 uzenet-preferences.h /usr/local/include/uzenet/uzenet-preferences.h
	install -Dm 0644 uzenet_preferences.py $(PYTHON_SITE)/uzenet_preferences.py
	install -Dm 0644 $(LIB) /usr/local/lib/$(LIB)

remove uninstall:
	rm -f /usr/local/bin/$(CLI) /usr/local/include/uzenet/uzenet-preferences.h /usr/local/lib/$(LIB) $(PYTHON_SITE)/uzenet_preferences.py

status:
	@test -x /usr/local/bin/$(CLI) && echo "uzenet-pref installed" || echo "uzenet-pref not installed"
	@test -d /var/lib/uzenet/preferences && echo "preference store present" || echo "preference store absent"

clean:
	rm -f $(OBJ) $(LIB) $(CLI) $(TEST)
