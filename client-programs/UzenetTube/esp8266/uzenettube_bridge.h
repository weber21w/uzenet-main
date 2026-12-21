/*
 * uzenettube_bridge.h - Modular ESP8266 BearSSL + High-Speed AVR Burst Bridge.
 *
 * Drop-in C++ class designed to either run standalone (uzenettube_esp.ino) or plug into
 * an existing Uzebox ESP8266 coprocessor firmware as a dedicated "stream mode".
 *
 * Key design choices for ESP8266 SSL/TLS co-existence:
 *   1. Uses BearSSL::WiFiClientSecure with setBufferSizes(2048, 512) — saves ~14 KiB heap!
 *      Requires the UzenetTube server (tls_server.py) capping writes to <= 1,536 B.
 *   2. Keeps only a 4 KiB staging ring + 1.5 KiB last-burst retransmit cache in ESP RAM;
 *      the ATmega644's 128 KiB SPI RAM owns the 3-4 second jitter buffer.
 *   3. Clock-matches ESP8266's 80 MHz UART divider to ATmega644 U2X0=1 divisors
 *      (1,194,030 baud vs AVR 1,193,182 baud = +0.07% error!).
 */
#pragma once

#include <Arduino.h>
#include <WiFiClientSecureBearSSL.h>

extern "C" {
#include "user_interface.h"
}

namespace UzenetTube {

/* Clock-matched baud rates (ESP8266 80 MHz APB / N vs AVR 28.636363 MHz) */
static constexpr uint32_t BAUD_CONTROL = 115200;
static constexpr uint32_t BAUD_447K    = 446927;  /* 80M / 179 -> AVR UBRR0=7 (-0.11%) */
static constexpr uint32_t BAUD_895K    = 898876;  /* 80M / 89  -> AVR UBRR0=3 (+0.45%) */
static constexpr uint32_t BAUD_1193K   = 1194030; /* 80M / 67  -> AVR UBRR0=2 (+0.07%) */
static constexpr uint32_t BAUD_1790K   = 1777778; /* 80M / 45  -> AVR UBRR0=1 (-0.67%) */

/* AVR -> ESP8266 1-byte VBLANK commands */
static constexpr uint8_t CMD_HOLD       = 0x00;
static constexpr uint8_t CMD_BURST_512  = 0x01;
static constexpr uint8_t CMD_BURST_640  = 0x02;
static constexpr uint8_t CMD_BURST_1536 = 0x03;
static constexpr uint8_t CMD_RETRY      = 0x04;
static constexpr uint8_t CMD_PAUSE      = 0x10;
static constexpr uint8_t CMD_RESUME     = 0x11;
static constexpr uint8_t CMD_SEEK_FWD   = 0x12;
static constexpr uint8_t CMD_SEEK_BACK  = 0x13;
static constexpr uint8_t CMD_STOP       = 0xFF;

static constexpr uint8_t BURST_MAGIC    = 0xA5;

/* Binary TLS multiplexed opcodes (matches tls_server.py — NO JSON!) */
static constexpr uint8_t MSG_PING       = 0x01;
static constexpr uint8_t MSG_SEARCH     = 0x02;
static constexpr uint8_t MSG_THUMB      = 0x03;
static constexpr uint8_t MSG_PLAY       = 0x04;
static constexpr uint8_t MSG_SEEK       = 0x05;
static constexpr uint8_t MSG_STOP       = 0x06;
static constexpr uint8_t MSG_QUIT       = 0x07;

static constexpr uint8_t MSG_PONG       = 0x81;
static constexpr uint8_t MSG_SEARCH_RES = 0x82;
static constexpr uint8_t MSG_THUMB_DATA = 0x83;
static constexpr uint8_t MSG_PLAY_ACK   = 0x84;
static constexpr uint8_t MSG_STREAM     = 0x85;
static constexpr uint8_t MSG_EOS        = 0x86;
static constexpr uint8_t MSG_ERR        = 0xFF;

static constexpr size_t STAGING_SIZE   = 4096; /* Power-of-2 ring buffer */
static constexpr size_t STAGING_MASK   = STAGING_SIZE - 1;
static constexpr size_t MAX_BURST_BODY = 1536;

class Bridge {
public:
    Bridge() : _head(0), _tail(0), _count(0), _seq(0), _lastBurstWireLen(0),
               _streaming(false), _tlsFrameRem(0), _tlsFrameType(0), _tlsHdrPos(0) {}

    /* Call once in setup(): bumps CPU to 160 MHz and configures low-RAM BearSSL */
    void begin(const uint8_t sha256Fingerprint[32], uint32_t streamBaud = BAUD_1193K) {
        system_update_cpu_freq(160);
        _streamBaud = streamBaud;
        _tls.setBufferSizes(2048, 512);
        if (sha256Fingerprint) {
            _tls.setFingerprint(sha256Fingerprint);
        } else {
            _tls.setInsecure(); /* Dev/LAN testing only */
        }
        Serial.begin(BAUD_CONTROL);
        Serial.setRxBufferSize(64);
    }

    bool connectServer(const char *host, uint16_t port) {
        _tls.stop();
        if (!_tls.connect(host, port)) {
            return false;
        }
        _tls.setNoDelay(true);
        return true;
    }

    bool isConnected() {
        return _tls.connected();
    }

    /* Send a raw binary control frame over the persistent TLS connection (NO JSON) */
    bool sendBinaryFrame(uint8_t msgType, const uint8_t *payload, uint16_t len) {
        if (len > 1533 || !_tls.connected()) return false;
        uint8_t hdr[3] = {
            msgType,
            static_cast<uint8_t>(len & 0xFF),
            static_cast<uint8_t>((len >> 8) & 0xFF)
        };
        if (_tls.write(hdr, 3) != 3) return false;
        if (len == 0) return true;
        return _tls.write(payload, len) == len;
    }

    /* Convenience helper: send binary MSG_PLAY (5 B header + source/video_id) */
    bool sendPlayRequest(const char *idOrSource, uint8_t targetKbps = 34, uint8_t ditherU8 = 166, uint16_t startSec = 0) {
        size_t slen = strlen(idOrSource);
        if (slen > 255) slen = 255;
        uint8_t buf[5 + 255];
        buf[0] = targetKbps;
        buf[1] = ditherU8;
        buf[2] = static_cast<uint8_t>(startSec & 0xFF);
        buf[3] = static_cast<uint8_t>((startSec >> 8) & 0xFF);
        buf[4] = static_cast<uint8_t>(slen);
        memcpy(buf + 5, idOrSource, slen);
        return sendBinaryFrame(MSG_PLAY, buf, static_cast<uint16_t>(5 + slen));
    }

    /* Switch UART to high-speed stream mode and start pumping TLS -> staging -> AVR */
    void enterStreamMode() {
        _head = _tail = _count = 0;
        _seq = 0;
        _lastBurstWireLen = 0;
        _tlsHdrPos = 0;
        _tlsFrameRem = 0;
        _streaming = true;
        Serial.flush();
        Serial.updateBaudRate(_streamBaud);
    }

    void exitStreamMode() {
        _streaming = false;
        Serial.flush();
        Serial.updateBaudRate(BAUD_CONTROL);
    }

    /* Call continuously from loop(): pumps TLS decrypt and responds immediately to AVR VBLANK byte */
    void poll() {
        if (!_streaming) return;

        /* 1. Service incoming AVR 1-byte VBLANK trigger with highest priority */
        if (Serial.available() > 0) {
            uint8_t cmd = static_cast<uint8_t>(Serial.read());
            handleAvrCommand(cmd);
        }

        /* 2. Pull decrypted stream bytes from BearSSL whenever staging buffer has room.
         *    When AVR sends CMD_HOLD (SPI RAM > 112 KiB), staging fills to 4 KiB and
         *    we stop reading _tls -> LwIP automatically advertises TCP window = 0! */
        pumpTlsToStaging();
    }

    size_t stagingCount() const { return _count; }
    bool isStreaming() const { return _streaming; }

private:
    BearSSL::WiFiClientSecure _tls;
    uint32_t _streamBaud = BAUD_1193K;

    uint8_t  _staging[STAGING_SIZE];
    size_t   _head, _tail, _count;

    uint8_t  _lastBurstWire[4 + MAX_BURST_BODY + 2];
    size_t   _lastBurstWireLen;
    uint8_t  _seq;
    bool     _streaming;

    uint8_t  _tlsHdr[3];
    uint8_t  _tlsHdrPos;
    uint8_t  _tlsFrameType;
    uint16_t _tlsFrameRem;

    static uint16_t crc16Ccitt(const uint8_t *data, size_t len) {
        uint16_t crc = 0xFFFF;
        for (size_t i = 0; i < len; i++) {
            crc ^= static_cast<uint16_t>(data[i]) << 8;
            for (uint8_t b = 0; b < 8; b++) {
                crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021)
                                     : static_cast<uint16_t>(crc << 1);
            }
        }
        return crc;
    }

    void pumpTlsToStaging() {
        if (!_tls.connected()) return;

        /* Cap reads per poll() so AVR command latency stays < 200 us */
        int budget = 512;
        while (budget > 0 && _tls.available() > 0) {
            if (_tlsFrameRem == 0) {
                /* Read 3-byte TLS control/stream frame header */
                int c = _tls.read();
                if (c < 0) break;
                _tlsHdr[_tlsHdrPos++] = static_cast<uint8_t>(c);
                budget--;
                if (_tlsHdrPos == 3) {
                    _tlsFrameType = _tlsHdr[0];
                    _tlsFrameRem  = static_cast<uint16_t>(_tlsHdr[1]) |
                                    (static_cast<uint16_t>(_tlsHdr[2]) << 8);
                    _tlsHdrPos = 0;
                    if (_tlsFrameType == MSG_EOS) {
                        /* EOS marker already inside AvTick stream; drain remaining staging */
                    }
                }
                continue;
            }

            if (_tlsFrameType != MSG_STREAM) {
                /* Discard non-stream response/control payloads while streaming */
                int c = _tls.read();
                if (c < 0) break;
                _tlsFrameRem--;
                budget--;
                continue;
            }

            size_t freeSpace = STAGING_SIZE - _count;
            if (freeSpace == 0) break; /* Backpressure: let TCP window close */

            size_t toRead = min(freeSpace, static_cast<size_t>(_tlsFrameRem));
            toRead = min(toRead, static_cast<size_t>(budget));
            /* Keep contiguous read up to ring end */
            size_t contig = min(toRead, STAGING_SIZE - _head);

            int got = _tls.read(_staging + _head, contig);
            if (got <= 0) break;

            _head = (_head + static_cast<size_t>(got)) & STAGING_MASK;
            _count += static_cast<size_t>(got);
            _tlsFrameRem -= static_cast<uint16_t>(got);
            budget -= got;
        }
    }

    void sendWireBufferChunked(const uint8_t *buf, size_t len) {
        size_t off = 0;
        while (off < len) {
            size_t avail = static_cast<size_t>(Serial.availableForWrite());
            if (avail > 0) {
                size_t n = min(avail, len - off);
                Serial.write(buf + off, n);
                off += n;
            } else {
                /* Keep Wi-Fi / WDT happy while hardware 128 B UART FIFO drains */
                yield();
            }
        }
    }

    void handleAvrCommand(uint8_t cmd) {
        if (cmd == CMD_HOLD) {
            return;
        }
        if (cmd == CMD_STOP) {
            exitStreamMode();
            return;
        }
        if (cmd == CMD_RETRY) {
            if (_lastBurstWireLen > 0) {
                sendWireBufferChunked(_lastBurstWire, _lastBurstWireLen);
            }
            return;
        }

        size_t reqBytes = 0;
        if (cmd == CMD_BURST_512)       reqBytes = 512;
        else if (cmd == CMD_BURST_640)  reqBytes = 640;
        else if (cmd == CMD_BURST_1536) reqBytes = 1536;
        else return;

        size_t n = min(reqBytes, _count);
        _lastBurstWire[0] = BURST_MAGIC;
        _lastBurstWire[1] = _seq++;
        _lastBurstWire[2] = static_cast<uint8_t>(n & 0xFF);
        _lastBurstWire[3] = static_cast<uint8_t>((n >> 8) & 0xFF);

        /* Pop n bytes from staging ring into burst cache */
        for (size_t i = 0; i < n; i++) {
            _lastBurstWire[4 + i] = _staging[_tail];
            _tail = (_tail + 1) & STAGING_MASK;
        }
        _count -= n;

        uint16_t crc = crc16Ccitt(_lastBurstWire, 4 + n);
        _lastBurstWire[4 + n]     = static_cast<uint8_t>(crc & 0xFF);
        _lastBurstWire[4 + n + 1] = static_cast<uint8_t>((crc >> 8) & 0xFF);
        _lastBurstWireLen = 4 + n + 2;

        sendWireBufferChunked(_lastBurstWire, _lastBurstWireLen);
    }
};

} // namespace UzenetTube
