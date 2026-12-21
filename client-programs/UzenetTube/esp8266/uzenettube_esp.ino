/*
 * uzenettube_esp.ino - Standalone ESP8266 coprocessor sketch for UzenetTube.
 *
 * Connects to Wi-Fi, establishes a persistent low-RAM BearSSL TLS 1.2 session
 * to tls_server.py, requests a live stream, and bridges AVR-paced 1.193 Mbps
 * VBLANK bursts with CRC-16 retransmit support.
 */

#include <ESP8266WiFi.h>
#include "uzenettube_bridge.h"

static const char *WIFI_SSID     = "YOUR_WIFI_SSID";
static const char *WIFI_PASS     = "YOUR_WIFI_PASSWORD";
static const char *SERVER_HOST   = "192.168.1.100";
static const uint16_t SERVER_PORT = 8443;

/* Paste the SHA-256 fingerprint printed by `python3 tls_server.py` (or pass nullptr for dev) */
static const uint8_t SERVER_SHA256[32] = {
    0x0a, 0x4f, 0x8f, 0xd2, 0x77, 0x85, 0xfb, 0x47,
    0x35, 0xb9, 0xb2, 0x57, 0x88, 0xac, 0x87, 0x5d,
    0x7f, 0x85, 0x66, 0xc2, 0x7e, 0xe5, 0x7e, 0x6b,
    0x77, 0x1f, 0x00, 0x94, 0x4b, 0x09, 0x91, 0xd5
};

static UzenetTube::Bridge g_bridge;

void setup() {
    WiFi.mode(WIFI_STA);
    WiFi.setSleepMode(WIFI_NONE_SLEEP); /* Minimize Wi-Fi jitter during streaming */
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) {
        delay(100);
    }

    /* Switch BAUD_1193K to BAUD_895K or BAUD_447K if breadboard wiring is noisy */
    g_bridge.begin(SERVER_SHA256, UzenetTube::BAUD_1193K);

    if (g_bridge.connectServer(SERVER_HOST, SERVER_PORT)) {
        g_bridge.sendPlayRequest("out/demo_source.mp4", 34);
        g_bridge.enterStreamMode();
    }
}

void loop() {
    g_bridge.poll();
}
