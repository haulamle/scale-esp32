# connect-dev.qcm.com.vn CA

Verified on 2026-12-22 using authenticated TLS, without credentials.
Chain: connect-dev.qcm.com.vn -> Let's Encrypt YE1 -> Root YE -> ISRG Root X2.
connect-dev-root-ca.pem is the self-signed ISRG Root X2 trust anchor.
Matched against https://letsencrypt.org/certs/isrg-root-x2.pem.
Reference: https://letsencrypt.org/certificates/

OpenSSL verified the hostname and server-provided chain with this explicit CA file.
The default CA directory was disabled; certificate verification was not bypassed.
Engine.IO 4 polling responded on the same host, port 443.
Authenticated API/Socket.IO and ESP32 hardware still need testing.

config.h contains the dev URL and verified PEM, leaving credentials blank.
Set WIFI_SSID, WIFI_PASSWORD, ACCESS_KEY locally and ADMIN_PIN in business_config.h.
Rebuild after entering configuration; existing build/release predates these files.
If the server changes CA hierarchy, verify and update the trust anchor.