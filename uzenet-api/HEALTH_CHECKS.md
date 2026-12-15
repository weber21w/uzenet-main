# Enrollment TLS health

`GET /api/health` and the directory manifest verify the primary enrollment
listener using its configured hostname and dedicated enrollment trust anchor.
The API reads `enrollment/enrollment.json` and `enrollment/enroll-ca.crt` beneath
`UZENET_ENROLLMENT_BASE` (default `/etc/uzenet`). It connects to loopback at
`UZENET_ENROLL_PORT` (default 34568), sends the configured hostname as SNI and
checks the certificate chain, hostname and validity dates. No client certificate
or private key is loaded by the probe.

After TLS succeeds, the probe sends `UZHEALTH1\n` and expects
`UZHEALTH1 OK\n`. This explicit health request is handled before enrollment
rate-limit/account processing. It does not request an invitation, issue a
credential, check the ROM catalog, or consume a guest/registration limit. The
listener records `enroll.health_checked` with status `ok` for successful probes.
Normal enrollment housekeeping still runs on the listener.

The entire local connect/handshake/reply exchange has a one-second deadline.
Results retain the existing five-second health cache. Browser HTTP readiness
continues using its TCP listener check; it is not a TLS endpoint.

Enrollment health reports `method: local_tls_verified` and a `tls_verified`
boolean. Missing/unreadable/invalid public trust configuration produces
`unknown / tls_config_unavailable` without a plaintext connection. Certificate
verification failures produce `offline / tls_verification_failed`. Transport,
reply and deadline failures remain offline with a short reason code. A valid
TLS connection with a bad application reply retains `tls_verified: true` while
reporting the service offline. The probe never relaxes TLS verification or
falls back to a bare TCP readiness result.

The former bare TCP enrollment check closed without a ClientHello and caused
false `enroll.tls_failed` audit records. A healthy probe now completes TLS and
the read-only acknowledgement; actual certificate failures remain visible.

Tests use real localhost TLS servers for valid trust, wrong CA, wrong hostname,
expired certificates, deadlines, invalid/empty replies, caching and a plain TCP
listener. The actual enrollment-handler tests also verify that health requests
work with exhausted enrollment quotas and leave account/certificate/invite/rate
tables unchanged.

Deploy `enroll_protocol.py`, `uzenet-enroll-server.py`, `server_directory.py` and
`app.py` together. Restart enrollment, then the API. This is a server-side change;
no UNTool/ESP firmware or certificate rotation is required.
