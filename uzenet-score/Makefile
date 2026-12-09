.PHONY: all test clean install remove status

all:
	@python3 -m py_compile server.py elo_core.py highscore_core.py protocol.py


test:
	@python3 tests/test_elo_core.py
	@python3 tests/test_highscore_core.py
	@python3 tests/test_sidecar_protocol.py
	@python3 tests/test_protocol_contract.py
	@$(CC) -std=c99 -Wall -Wextra tests/test_score_client_helpers.c -o /tmp/uzenet-score-client-test
	@/tmp/uzenet-score-client-test
	@rm -f /tmp/uzenet-score-client-test

clean:
	@rm -rf __pycache__ tests/__pycache__

install: all
	@chmod +x install-uzenet-score.sh
	@sudo ./install-uzenet-score.sh

remove:
	@chmod +x remove-uzenet-score.sh
	@sudo ./remove-uzenet-score.sh

status:
	@chmod +x status-uzenet-score.sh
	@./status-uzenet-score.sh
