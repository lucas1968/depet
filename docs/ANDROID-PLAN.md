# Android path · engineering proposal

Decision for the first two existing test phones: keep the tested JavaScript core and Canvas rendering behind a small Kotlin host. This repository has no APK, physical BLE transport, phone measurements or proven manufacturing cost. Do not commit to a native rewrite until a measured constraint demands one.

## 1. Offline habitat

- Build the single HTML artifact and package it as an Android asset. Use AndroidX WebKit [WebViewAssetLoader](https://developer.android.com/develop/ui/views/layout/webapps/load-local-content) for a dedicated local origin. Serve only the packaged assets, disallow external navigation and remove network dependencies. Retain the explicit pause control. Activate the simulation while the activity is in front and preserve a fixed clock on suspension.
- Keep JavaScript enabled only for this controlled surface. Pass a small, versioned message schema through an origin-restricted boundary. Accept a validated snapshot, an explicit archive request or a simulated radio event. Do not give the page general filesystem, device or network access.
- Establish parity in airplane mode using the 42, 97 and 7331 fixtures. Compare state and RNG at ticks 601 and 1,200 with the Node reference. If floating-point implementations diverge, record the first difference and define a portable arithmetic strategy before claiming cross-engine replay.
- Measure a 30-minute session on each phone. Record WebView version, frame distribution, power and thermal change against a dim, static screen at identical brightness. Test phone widths, onboarding without a radio permission, one-handed tap and hold, interrupted touch and reduced motion. Proposed first targets are a 95th percentile touch-to-visible response under 100 ms and no lost accepted touches across 20 cold restarts. These values are targets.

## 2. Identity and durable memory

- Start with an app-private, versioned [Room](https://developer.android.com/training/data-storage/room) database for snapshot bytes, model revision, sequence number and the previous valid generation. Write a validated generation in one transaction before acknowledging durable input. Preserve owner export, preview, confirmed import and recovery. Test process death during each phase, a full disk, a corrupted latest row, older Genesis imports and app updates.
- The browser demo uses deterministic local simulation IDs. For the device version, separate the owner's local key from a pet ID and from rotating discovery tokens. Generate long-term device keys locally. Review key backup, loss and owner-authorized transfer before trials. Do not transfer touch history, mood, raw journals, stable radio identifiers or relationship graphs to other devices by default. Keep backups off shared services unless deliberately enabled by the owner.

## 3. Two-device experiment, foreground first

- Start with an in-memory transport double. Proposed contract: discover, send a small typed encounter, accept or reject, disconnect. Validate version, nonce, expiration, peer proof and bounded payload before applying an event. Keep replay suppression, cooldown and expiring relationships independent of animation time. Model acceptance separately on both phones when only one acknowledgement arrives.
- Ask for nearby-device access only after the owner enables discovery. For apps targeting Android 12 or later, map the operations to the relevant runtime permissions for scanning, advertising and connecting. Verify legacy-device behavior separately. Consult [Bluetooth permissions](https://developer.android.com/develop/connectivity/bluetooth/bt-permissions) and [background BLE constraints](https://developer.android.com/develop/connectivity/bluetooth/ble/background). Denial or unavailable advertising must leave the offline pet fully functional.
- With synthetic identities, test two phones in both roles, ten approach/separation/reunion cycles, duplicate packets, malformed messages, out-of-order delivery and permission revocation. Log only aggregate diagnostics. Proposed gate is at least nine successful bilateral encounters out of ten in the foreground with zero double-counts or private payload fields. Record screen-off observations separately. Do not infer distance from radio signal alone.

## 4. Mesh and enclosure

Add a third device only after the two-device case works. Compare direct and relayed delivery, one-hop limits, expiry, loop suppression, battery cost and peer consent. Evaluate the actual Bitchat implementation and its license before deciding on an adapter. No compatibility claim is made here.

Use a single existing Android display first. Test the relationship between touch reach and screen size before choosing a second display or a continuous surface. Price the display, enclosure, radio, power, assembly, yield and compliance separately after obtaining comparable quotations. All purchases, manufacturing commitments and external trials require prior approval.
