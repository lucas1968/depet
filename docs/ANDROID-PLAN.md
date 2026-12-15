# Android implementation plan — proposal, not hardware validation
## Architecture
Start with a local WebView bundle to retain the JS engine and canvas renderer; Android host owns lifecycle, SQLite/Room durable persistence, touch events, and BLE adapter. Keep simulation pure and transport-independent. Later benchmark native Kotlin rendering/engine port only if needed. Do not require a network connection, account, or cloud model. Local storage currently contains a single versioned JSON snapshot; migrate to transactional per-life state, event log, and relationship records. Owner export/import and explicit deletion; avoid collecting real personal data.

## Milestones
A. Run the bundled app on two existing Android devices (no purchase); compare deterministic snapshots against Node fixtures; inspect touch latency and 30-minute frame/thermal/power measurements. Choose screen dimensions and budget based on measurement, not assumed hardware specs.
B. Add an authenticated local transport adapter with Bluetooth discovery + message exchange. Review actual Bitchat protocol implementation and license before claiming compatibility; no BLE mesh is currently implemented. Separate discovery, connection, peer identity, duplicate suppression, TTL/hop limits and payload validation. Use random ephemeral discovery identifiers and owner-controlled long-term identity keys; no automatic sharing of human touch memories. Social encounters are derived from validated peer messages. Handle permission denial and offline mode.
C. Test two then three devices: discovery/encounter logs, reconnects, repeated/invalid messages, relay if implemented, battery impact, screen-off behavior, privacy. Android BLE permission/lifecycle constraints require version-specific testing; do not assume continuous background operation.
D. Build physical prototype using existing hardware, assess BOM, enclosure, touch ergonomics and power. Founder approval required before purchases or manufacturing.

## Proposed wire envelope (not implemented)
`{version, messageId, ephemeralPeerId, type, ttl, payload, signature}`. Limit sizes, authenticate messages, deduplicate and rate limit; no location or human identity by default. Threat model before device trials.
