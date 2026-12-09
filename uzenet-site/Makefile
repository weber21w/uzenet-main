STATUS_SCRIPT := $(firstword $(wildcard status-uzenet-site.sh status-uzenet-api.sh))

.PHONY: all clean test install remove status

all:
	@echo "uzenet-site: no build step"

clean:
	@true

test:
	@node test_device_rename.js
	@python3 test_registration_ui.py
	@python3 test_rom_ui.py
	@python3 test_admin_dashboard_ui.py
	@python3 test_elo_ui.py
	@python3 test_highscore_ui.py
	@node --check app.js
	@node --check scores.js
	@node --check register.js
	@node --check account.js
	@node --check presence.js
	@node --check recover.js
	@node --check roms.js
	@node --check admin/admin.js

install:
	@chmod +x install-uzenet-site.sh
	@sudo ./install-uzenet-site.sh

remove:
	@chmod +x remove-uzenet-site.sh
	@sudo ./remove-uzenet-site.sh

status:
	@if [ -z "$(STATUS_SCRIPT)" ]; then echo "uzenet-site: no status script found"; exit 1; fi
	@chmod +x "$(STATUS_SCRIPT)"
	@./"$(STATUS_SCRIPT)"
