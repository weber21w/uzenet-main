#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parent
admin_html = (ROOT / "admin" / "index.html").read_text()
admin_js = (ROOT / "admin" / "admin.js").read_text()
rom_html = (ROOT / "roms.html").read_text()
rom_js = (ROOT / "roms.js").read_text()

assert "Room ROM ID" in admin_html
assert 'id="romFile"' in admin_html and 'accept=".uze,.hex,.bin"' in admin_html
assert 'api("/api/admin/roms"' in admin_js
assert 'method:"PUT"' in admin_js and 'method:"DELETE"' in admin_js
assert "ROM downloads temporarily unavailable" in rom_html
assert "/api/roms/latest.zip" not in rom_html and '<script src="/roms.js' not in rom_html
assert 'api("/api/roms")' in rom_js
assert "room_rom_id" in rom_js and "sha256" in rom_js
assert 'id="romReleaseNotes"' in admin_html
assert 'inspectUzeReleaseMarker' in admin_js and 'UZROMID1' in admin_js
assert '/publish`' in admin_js and '/releases/${rel.id}/select' in admin_js
assert 'Delete release' in admin_js and 'Release history' in admin_js
assert 'release_notes' in rom_js
print("PASS: official ROM admin history/publish/marker inspection; public download page disabled")

assert "romBuild" in admin_html
assert "rom.build" in admin_js and "rom.build" in rom_js
