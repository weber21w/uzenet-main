#!/usr/bin/env python3
from pathlib import Path
from html.parser import HTMLParser

ROOT = Path(__file__).resolve().parent
admin_html = (ROOT / "admin" / "index.html").read_text()
admin_js = (ROOT / "admin" / "admin.js").read_text()
rom_html = (ROOT / "roms.html").read_text()
rom_js = (ROOT / "roms.js").read_text()

assert "Room ROM ID" in admin_html
assert 'id="romFile"' in admin_html and 'accept=".uze,.hex,.bin"' in admin_html
assert 'api("/api/admin/roms"' in admin_js
assert 'method:"PUT"' in admin_js and 'method:"DELETE"' in admin_js
class Downloads(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = []
        self.ids = set()

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "a":
            self.links.append(attrs)
        if "id" in attrs:
            self.ids.add(attrs["id"])

downloads = Downloads()
downloads.feed(rom_html)
assert {"uzenet-radio", "uzenet-tool"} <= downloads.ids
assert any(link.get("download") == "UN_RADIO.UZE" and
           link.get("href", "").startswith("/api/roms/") and
           link["href"].endswith("/download") for link in downloads.links)
assert any(link.get("href", "").startswith("/api/roms/") and
           link["href"].endswith("/download") for link in downloads.links)
assert "/api/roms/latest.zip" not in rom_html and '<script src="/roms.js' not in rom_html
assert 'api("/api/roms")' in rom_js
assert "room_rom_id" in rom_js and "sha256" in rom_js
assert 'id="romReleaseNotes"' in admin_html
assert 'inspectUzeReleaseMarker' in admin_js and 'UZROMID1' in admin_js
assert '/publish`' in admin_js and '/releases/${rel.id}/select' in admin_js
assert 'Delete release' in admin_js and 'Release history' in admin_js
assert 'release_notes' in rom_js
print("PASS: official ROM admin history/publish/marker inspection and public single-ROM downloads")

assert "romBuild" in admin_html
assert "rom.build" in admin_js and "rom.build" in rom_js
