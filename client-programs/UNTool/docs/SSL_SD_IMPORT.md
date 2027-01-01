# Import a device identity from SD

Use this optional alternative to online enrollment when you already have an
issued UzeNet device certificate and its matching private key. A certificate
alone cannot authenticate. Importing a file does not create an identity on the
server, bypass guest policy, or make a revoked/expired certificate valid.

1. Put the complete identity in **SSL.CRT** in the SD card root, alongside the
   self-contained **UN_TOOL.UZE**. Do not rename the ROM. SSL.CRT is optional
   user input, not a required runtime sidecar.
2. Install compatible UzeNet firmware if necessary, then connect Wi-Fi.
3. Choose **Tools → Account / SSL → Import SSL.CRT from SD**. Alternatively, on **Account /
   register**, press **Select / keyboard 5** for the same import tool.
4. Check the destination server and press **A / Install**, or **B / Cancel**.
   The file format and bundled trust-root image are checked before confirmation.
   No ESP credentials are written if the file, AT mode, firmware or station IP
   checks fail. Installing replaces this ESP's trust roots, certificate and key.
5. Wait for **IMPORT COMPLETE - saved SSL verified**. This requires the same
   saved mutual-TLS/Room proof as online setup, including verification after an
   ESP reset. If writing succeeded but verification failed, the result says
   **Credentials installed; SSL not verified**; use **Repair saved SSL** after
   checking connectivity and the certificate's validity/status.
6. Remove SSL.CRT from the card after use and keep its private key private.
   The file is not deleted automatically, including on failure. A previously
   enabled SD Serial Dump records transmitted PKI bytes and therefore its key.

## Accepted formats

- **Combined PEM:** one `BEGIN CERTIFICATE` block and one unencrypted
  `BEGIN RSA PRIVATE KEY` (PKCS#1) or `BEGIN PRIVATE KEY` (RSA PKCS#8) block,
  in either order. PEM already contains Base64; no extra encoding is needed.
  A certificate chain with additional certificate blocks, encrypted keys and
  certificate-only files are rejected. Use the device's leaf certificate.
- **UZP2 binary:** the existing UzeNet ESP certificate/key bundle, renamed
  SSL.CRT. Binary bytes must be preserved, not edited as text.
- **UZP2 in Base64:** Base64 of that entire binary bundle, without another
  PEM header. Spaces, tabs and line breaks are ignored.

For text inputs, Windows CRLF, Unix LF, CR, blank lines, indentation and spaces
or tabs within the Base64 body are accepted. An optional UTF-8 BOM is accepted.
PEM headers/footers and 64-column LF body lines are normalized for the ESP.
The source file must be 1-8192 bytes; the staged PKI data must fit 4096 bytes.
Base64 padding and PEM DER sequence lengths are checked. These are format
checks; the server's mutual-TLS/Room proof checks whether the identity works.

For example, concatenate the issued leaf certificate PEM and its matching
unencrypted RSA private-key PEM into SSL.CRT. No manual ESP-AT partition packing
is necessary for PEM input. The importer uses the selected server's bundled
trust roots; it does not treat SSL.CRT as a replacement CA file.

## Implementation and validation

The importer is an embedded helper inside UN_TOOL.UZE, using previously unused
space in the fixed dependency payload. It does not change the padded download
size or require an extra program on SD. Its bounded SD reader uses 64 bytes;
credentials stage in SPI RAM bank 1 at E000-EFFF, preserving the serial dump
ring, handoff, Remote Help and diagnostic state. Staging is cleared when the
tool exits or before waiting for final TLS verification. It adds no interrupt
masking or changes to UART/HSYNC timing.

`tests/test_ssl_import.py` uses disposable OpenSSL credentials to check PEM,
PKCS#8, both bundle formats, normalization, malformed/truncated/oversized input,
read errors, exact PKI output and staging cleanup. `ssl_import_ui_test.c` checks
cancel/preflight write guards, incomplete PKI errors and verified-only completion.
Hardware verification remains pending.
