#ifndef UZENET_RADIO_URL_POLICY_H
#define UZENET_RADIO_URL_POLICY_H

#include <stddef.h>
#include <stdint.h>
#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UZENET_RADIO_URL_HOST_MAX 253u

/* Parse and validate the HTTP(S) URL shape without performing DNS. */
int uzenet_radio_url_syntax_allowed(const char *url);

/* Return nonzero only for globally routable IPv4/IPv6 destinations. */
int uzenet_radio_sockaddr_is_public(const struct sockaddr *address);

/*
 * Resolve the URL hostname and require every returned address to be public.
 * This must be called immediately before each network fetch/open and again for
 * any redirect or playlist-provided URL.
 */
int uzenet_radio_url_destination_allowed(const char *url);

#ifdef __cplusplus
}
#endif

#endif
