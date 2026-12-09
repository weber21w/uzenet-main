#include "../uzenet-radio-url-policy.h"

#include <arpa/inet.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int v4(const char *text)
{
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    assert(inet_pton(AF_INET, text, &sa.sin_addr) == 1);
    return uzenet_radio_sockaddr_is_public((const struct sockaddr *)&sa);
}

static int v6(const char *text)
{
    struct sockaddr_in6 sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin6_family = AF_INET6;
    assert(inet_pton(AF_INET6, text, &sa.sin6_addr) == 1);
    return uzenet_radio_sockaddr_is_public((const struct sockaddr *)&sa);
}

int main(void)
{
    assert(uzenet_radio_url_syntax_allowed("https://radio.example.org/live"));
    assert(uzenet_radio_url_syntax_allowed("http://8.8.8.8:8000/live"));
    assert(uzenet_radio_url_syntax_allowed("https://[2606:4700:4700::1111]/live"));
    assert(!uzenet_radio_url_syntax_allowed("file:///etc/passwd"));
    assert(!uzenet_radio_url_syntax_allowed("http://localhost/live"));
    assert(!uzenet_radio_url_syntax_allowed("http://printer/live"));
    assert(!uzenet_radio_url_syntax_allowed("http://user:pass@example.org/live"));
    assert(!uzenet_radio_url_syntax_allowed("http://example.org:0/live"));
    assert(!uzenet_radio_url_syntax_allowed("http://[::1]/live"));

    assert(v4("8.8.8.8"));
    assert(!v4("127.0.0.1"));
    assert(!v4("10.0.0.1"));
    assert(!v4("100.64.0.1"));
    assert(!v4("169.254.169.254"));
    assert(!v4("172.16.0.1"));
    assert(!v4("192.168.1.1"));
    assert(!v4("198.18.0.1"));
    assert(!v4("224.0.0.1"));

    assert(v6("2606:4700:4700::1111"));
    assert(!v6("::1"));
    assert(!v6("fe80::1"));
    assert(!v6("fd00::1"));
    assert(!v6("2001:db8::1"));
    assert(!v6("::ffff:192.168.1.1"));

    /* Literal addresses make destination validation deterministic. */
    assert(uzenet_radio_url_destination_allowed("https://8.8.8.8/live"));
    assert(!uzenet_radio_url_destination_allowed("http://127.0.0.1/live"));
    assert(!uzenet_radio_url_destination_allowed("http://169.254.169.254/latest/meta-data"));

    puts("PASS: public-destination URL policy and SSRF address exclusions");
    return 0;
}
