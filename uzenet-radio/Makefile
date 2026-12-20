CC := gcc
PKG_CONFIG := pkg-config

FFMPEG_PKGS := libavformat libavcodec libswresample libavutil libcurl icu-i18n
CPPFLAGS :=
CFLAGS   := -std=c11 -Wall -Wextra -O2
FFMPEG_CFLAGS = $(shell $(PKG_CONFIG) --cflags $(FFMPEG_PKGS))
FFMPEG_LIBS   = $(shell $(PKG_CONFIG) --libs $(FFMPEG_PKGS))
LDFLAGS  := -pthread -lm

COMMON_PREFS := ../uzenet-common/uzenet-preferences.c

SRC      := uzenet-radio-server.c uzenet-radio-protocol.c uzenet-radio-clock.c uzenet-radio-wallclock.c uzenet-radio-search.c uzenet-radio-defaults.c uzenet-radio-favorites.c uzenet-radio-buttons.c uzenet-radio-playlist.c uzenet-radio-playlist-fetch.c uzenet-radio-state.c uzenet-radio-manifest.c uzenet-radio-settings.c uzenet-radio-tracks.c uzenet-radio-metadata.c uzenet-radio-dsp.c uzenet-radio-health.c uzenet-radio-url-policy.c $(COMMON_PREFS) ../uzenet-audit/native.c
TARGET   := uzenet-radio-server
TEST     := tests/test_protocol
SEARCH_TEST := tests/test_search
FAVORITES_TEST := tests/test_favorites
BUTTONS_TEST := tests/test_buttons
PLAYLIST_TEST := tests/test_playlist
PLAYLIST_FETCH_PROBE := tests/playlist_resolve_probe
CLOCK_TEST := tests/test_clock
STATE_TEST := tests/test_state
MANIFEST_TEST := tests/test_manifest
SETTINGS_TEST := tests/test_settings
TRACKS_TEST := tests/test_tracks
METADATA_TEST := tests/test_metadata
DSP_TEST := tests/test_dsp
HEALTH_TEST := tests/test_health
URL_POLICY_TEST := tests/test_url_policy

.PHONY: all clean test test-live-search install remove uninstall status

all: $(TARGET)

$(TARGET) $(FAVORITES_TEST) $(BUTTONS_TEST) $(MANIFEST_TEST) $(PLAYLIST_FETCH_PROBE): uzenet-radio-source-policy.h

tests/test_source_diagnostics: tests/test_source_diagnostics.c $(SRC)
	$(CC) $(CPPFLAGS) -DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1 $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $(filter-out uzenet-radio-server.c,$(SRC)) tests/test_source_diagnostics.c $(LDFLAGS) $(FFMPEG_LIBS)

$(TARGET): ../uzenet-common/uzenet-radio-refill.h
tests/test_source_pacing tests/test_credit: ../uzenet-common/uzenet-radio-refill.h

$(TARGET): ../uzenet-common/uzenet-radio-pcm.h uzenet-radio-debug.h uzenet-radio-wallclock.h uzenet-radio-spectrum.h $(SRC) uzenet-radio-protocol.h uzenet-radio-clock.h uzenet-radio-search.h uzenet-radio-defaults.h uzenet-radio-favorites.h uzenet-radio-buttons.h uzenet-radio-playlist.h uzenet-radio-playlist-fetch.h uzenet-radio-state.h uzenet-radio-manifest.h uzenet-radio-settings.h ../uzenet-common/uzenet-preferences.h uzenet-radio-tracks.h uzenet-radio-metadata.h uzenet-radio-dsp.h uzenet-radio-url-policy.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $(SRC) $(LDFLAGS) $(FFMPEG_LIBS)

$(TEST): ../uzenet-common/uzenet-radio-pcm.h tests/test_protocol.c uzenet-radio-protocol.c uzenet-radio-protocol.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-protocol.c tests/test_protocol.c

$(CLOCK_TEST): tests/test_clock.c uzenet-radio-clock.c uzenet-radio-clock.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-clock.c tests/test_clock.c

$(SEARCH_TEST): tests/test_search.c uzenet-radio-search.c uzenet-radio-search.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-search.c tests/test_search.c

$(FAVORITES_TEST): tests/test_favorites.c uzenet-radio-favorites.c uzenet-radio-favorites.h uzenet-radio-defaults.c uzenet-radio-defaults.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-defaults.c uzenet-radio-favorites.c tests/test_favorites.c

$(BUTTONS_TEST): tests/test_buttons.c uzenet-radio-buttons.c uzenet-radio-buttons.h uzenet-radio-defaults.c uzenet-radio-defaults.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-defaults.c uzenet-radio-buttons.c tests/test_buttons.c

$(STATE_TEST): tests/test_state.c uzenet-radio-state.c uzenet-radio-state.h
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-state.c tests/test_state.c

$(MANIFEST_TEST): tests/test_manifest.c uzenet-radio-manifest.c uzenet-radio-manifest.h uzenet-radio-search.h uzenet-radio-defaults.c uzenet-radio-defaults.h
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-defaults.c uzenet-radio-manifest.c tests/test_manifest.c

$(SETTINGS_TEST): tests/test_settings.c uzenet-radio-settings.c uzenet-radio-settings.h $(COMMON_PREFS) ../uzenet-common/uzenet-preferences.h
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-settings.c $(COMMON_PREFS) tests/test_settings.c

$(TRACKS_TEST): tests/test_tracks.c uzenet-radio-tracks.c uzenet-radio-tracks.h
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-tracks.c tests/test_tracks.c

$(METADATA_TEST): tests/test_metadata.c uzenet-radio-metadata.c uzenet-radio-metadata.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-metadata.c tests/test_metadata.c

$(DSP_TEST): tests/test_dsp.c uzenet-radio-dsp.c uzenet-radio-dsp.h uzenet-radio-settings.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-dsp.c tests/test_dsp.c

$(HEALTH_TEST): tests/test_health.c uzenet-radio-health.c uzenet-radio-health.h
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-health.c tests/test_health.c


$(URL_POLICY_TEST): tests/test_url_policy.c uzenet-radio-url-policy.c uzenet-radio-url-policy.h
	$(CC) -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-url-policy.c tests/test_url_policy.c

$(PLAYLIST_TEST): tests/test_playlist.c uzenet-radio-playlist.c uzenet-radio-playlist.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ uzenet-radio-playlist.c tests/test_playlist.c

test: tests/test_source_diagnostics tests/test_encoded_transport tests/test_search_playback tests/test_spectrum_transport tests/test_command_dispatch tests/test_audio47 tests/test_source_pacing tests/test_wallclock tests/test_credit tests/test_spectrum $(TEST) $(CLOCK_TEST) $(SEARCH_TEST) $(FAVORITES_TEST) $(BUTTONS_TEST) $(PLAYLIST_TEST) $(STATE_TEST) $(MANIFEST_TEST) $(SETTINGS_TEST) $(TRACKS_TEST) $(METADATA_TEST) $(DSP_TEST) $(HEALTH_TEST) $(URL_POLICY_TEST) tests/test_firmware_debug
	./tests/test_encoded_transport
	python3 tests/test_source_pacing.py
	python3 tests/test_source_diagnostics.py
	./tests/test_search_playback
	./tests/test_spectrum_transport
	./tests/test_command_dispatch
	./tests/test_firmware_debug
	./tests/test_wallclock
	./tests/test_credit
	./tests/test_spectrum
	./$(TEST)
	./$(CLOCK_TEST)
	./$(SEARCH_TEST)
	./$(FAVORITES_TEST)
	./$(BUTTONS_TEST)
	./$(PLAYLIST_TEST)
	./$(STATE_TEST)
	./$(MANIFEST_TEST)
	./$(SETTINGS_TEST)
	./$(TRACKS_TEST)
	./$(METADATA_TEST)
	./$(DSP_TEST)
	./$(HEALTH_TEST)
	./$(URL_POLICY_TEST)
	python3 tests/test_playlist_fetch.py
	python3 tests/test_daemon_sessions.py
	python3 tests/test_adaptation.py
	python3 tests/test_resilience.py
	python3 tests/test_preferences.py
	python3 tests/test_station_health.py
	python3 tests/test_worker_limits.py
	python3 tests/test_shared_upstream.py

test-live-search:
	python3 tests/test_live_search.py

install: all
	@chmod +x install-uzenet-radio.sh
	@sudo ./install-uzenet-radio.sh

remove: uninstall

uninstall:
	@chmod +x remove-uzenet-radio.sh
	@sudo ./remove-uzenet-radio.sh

status:
	@chmod +x status-uzenet-radio.sh
	@./status-uzenet-radio.sh

clean:
	rm -f $(TARGET) $(TEST) $(SEARCH_TEST) $(FAVORITES_TEST) $(BUTTONS_TEST) $(PLAYLIST_TEST) $(PLAYLIST_FETCH_PROBE) $(CLOCK_TEST) $(STATE_TEST) $(MANIFEST_TEST) $(SETTINGS_TEST) $(TRACKS_TEST) $(METADATA_TEST) $(DSP_TEST) $(HEALTH_TEST) $(URL_POLICY_TEST) tests/test_source_pacing

tests/test_spectrum: tests/test_spectrum.c uzenet-radio-spectrum.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -o $@ $< -lm

tests/test_spectrum_transport: tests/test_spectrum_transport.c $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)

tests/test_command_dispatch: tests/test_command_dispatch.c $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)
tests/test_search_playback: tests/test_search_playback.c $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)

tests/test_credit: tests/test_credit.c $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)

tests/test_source_pacing: tests/test_source_pacing.c $(SRC)
	$(CC) $(CPPFLAGS) -DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1 $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)



tests/test_wallclock: tests/test_wallclock.c uzenet-radio-wallclock.c uzenet-radio-wallclock.h $(COMMON_PREFS)
	$(CC) -D_POSIX_C_SOURCE=200809L $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< uzenet-radio-wallclock.c $(COMMON_PREFS) $(FFMPEG_LIBS)

tests/test_firmware_debug: tests/test_firmware_debug.c uzenet-radio-debug.h
	$(CC) -std=c11 -Wall -Wextra -Werror -O2 -pthread -o $@ $<

test-firmware-debug: tests/test_firmware_debug
	./tests/test_firmware_debug

tests/test_audio47: tests/test_audio47.c uzenet-radio-protocol.c uzenet-radio-protocol.h ../uzenet-common/uzenet-radio-pcm.h ../client-programs/UzenetRadio/radio_client_protocol.c
	$(CC) $(CFLAGS) -DRADIO_NATIVE47=1 -o $@ tests/test_audio47.c uzenet-radio-protocol.c ../client-programs/UzenetRadio/radio_client_protocol.c

tests/test_encoded_transport: tests/test_encoded_transport.c $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)

.PHONY: test-encoded-quality
test: test-encoded-quality
test-encoded-quality: tests/test_encoded_quality
	./tests/test_encoded_quality

tests/test_encoded_quality: tests/test_encoded_quality.c $(SRC)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(FFMPEG_CFLAGS) -o $@ $< $(filter-out uzenet-radio-server.c,$(SRC)) $(LDFLAGS) $(FFMPEG_LIBS)
