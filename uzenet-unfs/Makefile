.PHONY: all test clean install remove status
all:
	@echo "UNFS is built into Room; make -C ../uzenet-room builds the service."
test:
	python3 tests/test_service.py -v
	python3 tests/test_external.py -v
	python3 tests/test_room_tls.py
clean:
	@true
install:
	install -d -m 755 /usr/local/lib/uzenet-unfs /etc/uzenet/unfs /var/lib/uzenet/unfs
	install -m 755 index_catalog.py /usr/local/lib/uzenet-unfs/index_catalog.py
	install -m 644 exports.example.json metadata.example.csv /etc/uzenet/unfs/
remove:
	rm -rf /usr/local/lib/uzenet-unfs
status:
	@test ! -f /var/lib/uzenet/unfs/catalog.sqlite3 || ls -l /var/lib/uzenet/unfs/catalog.sqlite3

.PHONY: install-external test-external
install-external:
	./install-external.sh

test-external:
	python3 tests/test_external.py -v

.PHONY: remove-external
remove-external:
	-systemctl disable --now uzenet-unfs-external.service uzenet-unfs-external-gc.timer
	rm -f /etc/systemd/system/uzenet-unfs-external.service /etc/systemd/system/uzenet-unfs-external-gc.service /etc/systemd/system/uzenet-unfs-external-gc.timer /etc/systemd/system/uzenet-room.service.d/unfs-external.conf
	systemctl daemon-reload

remove: remove-external
