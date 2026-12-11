# Security policy

## Supported releases

Only the latest signed stable release listed in [ota/stable.json](ota/stable.json) receives security fixes. Candidate builds and older experimental releases are unsupported.

## Report a vulnerability

Use [GitHub private vulnerability reporting](https://github.com/iPepew/PEPEW-Clock/security/advisories/new) if enabled. If unavailable, open a minimal issue requesting a private contact channel; do not post exploit details, logs containing credentials, private signing keys, Wi-Fi passwords, tokens or flash dumps in public issues. Never send the OTA private key.

Please include firmware version, hardware profile, affected component, expected/observed behavior and redacted reproduction details. The maintainer will review reports when available; no response SLA is promised.

## Release security

OTA is authenticated by ECDSA P-256, SHA-256 and HTTPS. The public verification key is intentionally public. Keep the signing key offline and in the restricted OTA environment; never commit it. The hardware secure-boot/flash-encryption status must be verified per device. Stratum may be plaintext; use a trusted network until authenticated TLS is implemented and validated.

See [security hardening notes](docs/SECURITY_HARDENING_RU.md).

### Local Access from v1.6.6
The branded LAN login uses a one-time HMAC-SHA256 challenge and an expiring HttpOnly/SameSite cookie bound to the peer IP; POST controls retain CSRF protection. The configured permanent password is not submitted in the form. This is still ordinary HTTP, not TLS: a hostile LAN can intercept the session cookie, tamper with JavaScript or attempt offline guesses against captured proof. It is not equivalent to HTTPS and must not be exposed outside a trusted private network. Use a strong random access password. Starting with 1.6.7, the separate Windows Monitor API is removed; downloads require the existing LAN session. Legacy NVS credentials are migrated without changing the owner password; an unchanged legacy entry may remain for rollback compatibility. Explicit credential changes disable the legacy entry.
