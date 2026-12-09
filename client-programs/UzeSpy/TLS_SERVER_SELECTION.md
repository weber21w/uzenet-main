# UzeNet server selection and TLS ownership

Server selection and persistent network identity now belong to **UNTool and
the ESP8266**, not UzeSpy.

UNTool provisions:

- Wi-Fi association;
- the preferred UzeNet hostname;
- the ESP TLS client certificate/private key;
- the ESP auto-link setting for that preferred server;
- persistent/default UART baud **9600**.

After Wi-Fi obtains an address, the UzeNet AT extension opens the preferred
server's SSL connection itself. UzeSpy therefore contains no hostname, device
code, TLS configuration or `CIPSTART` path.

## UzeSpy boot contract

UzeSpy starts the AVR UART at 9600 in the provisioned transparent TLS stream.
It sends raw `37` (hex) and waits for the server's raw `38` reply before sending
the certificate-only Room probe:

```text
20 <rom-id:8> 26 00 00 35 <mode>
```

A complete RSVP response proves identification. RSVP zero is a valid connected
lobby with no reserved game; it is not an authentication failure.

UzeSpy then leaves the transparent stream using `+++` with at least one second
of silence on each side, sends `AT+UART_CUR=115200,8,1,0,0`, switches the AVR to
115200, and verifies AT responsiveness. `AT+CIPSEND` resumes the same transparent
connection. Normal tunnel traffic uses raw bytes in both directions. The older
`+IPD` parser remains available during AT operation; it is not used for normal
transparent traffic.

UzeSpy never issues `UART_DEF`; module reset restores the provisioned 9600 baud,
and the client realigns its USART before reconnecting. The network pump runs
continuously, but startup delays and timeouts advance only once per video frame.

If auto-link/certificate login stops working, there is intentionally no host or
credential editor inside UzeSpy. Run UNTool to repair provisioning.
