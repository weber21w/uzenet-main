CC ?= cc
FW = ../custom-firmware
SOURCES = $(addprefix $(FW)/src/un_,wire.c endpoint.c services.c game.c client.c direct.c relay.c pace.c oob.c)
.PHONY: all test
all: endpoint.so packet-frontend
packet-frontend: packet_frontend.c native_gateway.c native_gateway.h
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror $(shell pkg-config --cflags libwebsockets json-c) packet_frontend.c native_gateway.c $(shell pkg-config --libs libwebsockets json-c) -lcrypto -o $@
endpoint.so: endpoint.c $(SOURCES) $(wildcard $(FW)/include/*.h)
	$(CC) -std=c99 -O2 -Wall -Wextra -Werror -fPIC -shared -I$(FW)/include endpoint.c $(SOURCES) -lcrypto -o $@
test: all
	python3 test_lichess_gateway.py
	node test_web_lichess.js
	python3 test_uzespy_gateway.py
	python3 test_uzespy_lobby.py
	python3 test_browser_chat.py
	python3 test_endpoint_latency.py
	python3 test_wide_gateway.py
	python3 test_native_frontend.py
	python3 test_native_recovery.py
	python3 test_uart_timing.py
	python3 test_bootstrap_probe.py
	python3 test_packet_gateway.py
	python3 test_guests.py
	python3 test_uzeweb_gateway.py
	python3 test_web_guests.py
	python3 test_bridge.py
	python3 test_bridge.py --guests
	python3 test_bridge.py --mixed
	python3 test_bridge.py --packets
	python3 test_bridge.py --packets --guests
	python3 test_bridge.py --packets --mixed
	python3 test_bridge.py --native
	python3 test_bridge.py --native --guests
	python3 test_bridge.py --native --mixed
