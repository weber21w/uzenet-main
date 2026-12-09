# UzeNet ESP8266 client certificates

Provisioning V2 normally creates a unique RSA-2048 client credential during
forum-invitation enrollment. The server wraps it as `UZP2`, containing complete
ESP-AT 2.3 `client_cert` and `client_key` PKI images. UNTool stages the response
in SPI RAM and installs the named partitions with `AT+SYSFLASH`; no certificate
file is placed on the user's SD card.

The account database stores certificate metadata and the SHA-256 digest of DER
SubjectPublicKeyInfo used by Identity/Room. It does not store the private key.
The temporary server-side enrollment bundle is mode 0600 and is removed after
activation or terminal invitation state.

Manual certificate-generation/inspection scripts in this directory remain
developer tools. Normal users should enroll or repair through UNTool using an
ACCOUNT, DEVICE, or REPLACE/RECOVER invitation from the administrator.

A damaged credential partition or replacement ESP uses the same transactional
replacement path: the old logical device remains valid until the newly installed
key proves possession through Room, then the old credential is revoked.
