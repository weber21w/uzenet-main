.PHONY: all clean test install remove status

all:
	@echo "uzenet-api: no build step"

clean:
	@true

test:
	@python3 tests/test_remote_help.py
	@python3 tests/test_remote_help_resume.py
	@python3 tests/test_presence.py
	@python3 tests/test_admin_messages.py
	@python3 tests/test_server_directory.py
	@python3 tests/test_directory_tls_health.py
	@python3 tests/test_development_certificates.py
	@python3 tests/test_esp_cert.py
	@python3 tests/test_invite_enrollment.py
	@python3 tests/test_guest_enrollment.py
	@python3 tests/test_guest_pass_admin.py
	@python3 tests/test_console_accounts.py
	@python3 tests/test_invite_adversarial.py
	@python3 tests/test_enrollment_ca_lifecycle.py
	@python3 tests/test_enrollment_ca_overlap_e2e.py
	@python3 tests/test_certificate_lifecycle_policy.py
	@python3 tests/test_years_forward_lifecycle.py
	@python3 tests/test_provisioning_contract.py
	@python3 tests/test_signup_email.py
	@python3 tests/test_registration.py
	@python3 tests/test_admin.py
	@python3 tests/test_admin_invites.py
	@python3 tests/test_admin_lifecycle.py
	@python3 tests/test_elo.py
	@python3 tests/test_highscores.py
	@python3 tests/test_rom_identity.py
	@python3 tests/test_rom_catalog.py
	@python3 tests/test_updater_downloads.py
	@python3 tests/test_schema_upgrade.py
	@python3 tests/test_device_pairing.py
	@python3 tests/test_account_enrollment.py
	@python3 tests/test_admin_audit_lookup.py
	@python3 tests/test_fujinet_names.py
	@python3 tests/test_public_tool_update.py
	@python3 tests/test_timezone.py
	@python3 tests/test_replays.py
	@python3 tests/test_phone_api.py

install:
	@chmod +x install-uzenet-api.sh
	@sudo ./install-uzenet-api.sh

remove:
	@chmod +x remove-uzenet-api.sh
	@sudo ./remove-uzenet-api.sh

status:
	@chmod +x status-uzenet-api.sh
	@./status-uzenet-api.sh
