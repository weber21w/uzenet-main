/*
 * uzenet-phone.h -- Shared binary protocol for UzeNet Phone (TUNNEL_PHONE = 12)
 *
 * Control frames ride over the authenticated UzeNet Room TLS tunnel (tid=12),
 * while low-latency voice media uses UzeNet Voice ('U','V') UDP datagrams
 * authenticated with a per-call random 32-bit session_token (room_id).
 */
#ifndef UZENET_PHONE_H
#define UZENET_PHONE_H

#include <stdint.h>

#define PHN_PROTO_VER           1u
#define PHN_TUNNEL_ID           12u
#define PHN_DEFAULT_UDP_PORT    57431u
#define PHN_MAX_DIGITS          20u

/* Client -> Server opcodes */
#define PHN_CL_HELLO            0x01u  /* [op][proto_ver] */
#define PHN_CL_DIAL             0x02u  /* [op][flags][len][ascii_digits...] */
#define PHN_CL_HANGUP           0x03u  /* [op] */
#define PHN_CL_DTMF             0x04u  /* [op][digit_ascii] */
#define PHN_CL_ANSWER           0x05u  /* [op] */
#define PHN_CL_PING             0x06u  /* [op] */

/* Server -> Client opcodes */
#define PHN_SV_INFO             0x81u  /* [op][caps][trunk_kind][daily_be16][used_be16][max_call_be16][udp_port_be16] */
#define PHN_SV_MEDIA_READY      0x82u  /* [op][token_be32][udp_port_be16][net_codec][rem_be16][trunk_kind] */
#define PHN_SV_STATE            0x83u  /* [op][call_state][reason][rem_be16] */
#define PHN_SV_CALLER_ID        0x84u  /* [op][len][ascii...] */
#define PHN_SV_PONG             0x86u  /* [op] */

/* Info capabilities */
#define PHN_CAP_OUTBOUND        (1u << 0)
#define PHN_CAP_DTMF            (1u << 1)
#define PHN_CAP_ULAW8           (1u << 2)
#define PHN_CAP_ADPCM4          (1u << 3)

/* Selected trunk kind */
#define PHN_TRUNK_NONE          0u
#define PHN_TRUNK_SHARED        1u
#define PHN_TRUNK_PERSONAL      2u

/* Call states */
#define PHN_CS_IDLE             0u
#define PHN_CS_DIALING          1u
#define PHN_CS_RINGING          2u
#define PHN_CS_ACTIVE           3u
#define PHN_CS_ENDED            4u
#define PHN_CS_ERROR            5u

/* Reason / error codes */
#define PHN_RSN_OK              0u
#define PHN_RSN_GUEST_DENIED    1u
#define PHN_RSN_NO_PERMISSION   2u
#define PHN_RSN_QUOTA_EXCEEDED  3u
#define PHN_RSN_NUMBER_BLOCKED  4u
#define PHN_RSN_NO_TRUNK        5u
#define PHN_RSN_BUSY            6u
#define PHN_RSN_NO_ANSWER       7u
#define PHN_RSN_SIP_AUTH_FAIL   8u
#define PHN_RSN_SIP_ERROR       9u
#define PHN_RSN_RATE_LIMITED    10u
#define PHN_RSN_TRUNK_BUSY      11u
#define PHN_RSN_TIME_LIMIT      12u
#define PHN_RSN_REMOTE_BYE      13u
#define PHN_RSN_BAD_NUMBER      14u

#endif /* UZENET_PHONE_H */
