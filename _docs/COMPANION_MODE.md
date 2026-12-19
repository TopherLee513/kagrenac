# Companion Mode plan

## Product intent

Companion Mode lets a player explicitly broadcast a read-only game session to
other Godowind devices. A joined device can display the player's current map,
location, health/fatigue/magicka or game-specific status, recent notifications,
and selected context such as active quest/objective. It is a second-screen
companion view, not remote gameplay control and not a replacement for the
player's save.

## Session flow

1. The host taps **Broadcast** from the in-game HUD or pause panel. The first
   release is LAN-only and clearly shows what data will be shared.
2. Godowind opens a join sheet with a short-lived pairing code and QR code.
   Nearby devices may discover a host on the local network; manual code entry
   remains available when discovery is disabled by the OS/router.
3. The host approves each viewer, sees the connected device list, and can
   remove any viewer or stop broadcasting immediately.
4. A viewer opens **Join Broadcast**, scans/enters the code, and lands in a
   touch-friendly Pip-Boy-style companion dashboard. The core screens are Map,
   Inventory, Status, and Quests, with notifications shown alongside relevant
   updates. It cannot issue game actions.
5. Disconnection returns the viewer to the join screen. Reconnection requires
   a live session token; no persistent account or background rebroadcast is
   created.

## Data and authority

- The game process remains authoritative. Companion devices receive snapshots
  and deltas; they never send movement, inventory changes, console commands,
  or save mutations.
- Keep the protocol game-neutral: session/version metadata, selected game ID,
  current cell/worldspace and transform, map viewport/POIs/fog state when
  available, compact status values, active objective labels, and ordered
  notifications. Unknown optional fields are ignored by older clients.
- Send derived UI data, not ESM/ESP records, BSA contents, save files, or
  proprietary assets. A viewer may render its own locally installed map art;
  otherwise the host can send a bounded map image/tile chosen by the user.
- Add per-category share controls for location, status, quest text, and
  notifications. Default to location/status only; do not broadcast player
  name or save metadata unless explicitly enabled.

## Network boundary and trust

- Define an engine-neutral `CompanionSession` state model and versioned
  message schema first; place socket/discovery code behind a transport
  interface so Godowind UI and game state do not depend on Godot networking.
- Ship LAN pairing first. Require an authenticated encrypted transport before
  exposing the session beyond the device's local network. Do not invent custom
  cryptography. Evaluate platform-supported TLS/WebRTC backends and their
  licenses, Android permissions, console SDK availability, and offline build
  impact before choosing a backend.
- Pairing credentials are random, short-lived, single-session secrets. Limit
  peers, message sizes, update frequency, and map payload dimensions; reject
  malformed or unsupported protocol versions.
- Broadcast is off by default, stops when the host leaves the game, and has a
  visible active indicator plus a one-tap stop control. Do not open router
  ports or use a cloud relay in the first release.

## UI layout

- Host: a compact **Broadcast** action in Pause/Gameplay Menu opens a modal
  with QR/code, sharing toggles, peers, connection status, and **Stop**.
- Viewer: large touch targets and a persistent disconnect/session label;
  Map is the default tab, with Inventory, Status, and Quests as peer screens.
  Notifications appear as a list or contextual updates rather than replacing
  those core screens. Desktop supports mouse, keyboard, and controller
  navigation through the same views.
- Respect safe areas, rotation, varying aspect ratios, and small phones. Avoid
  duplicating gameplay HUD controls on the companion screen.

## Delivery phases

- [ ] Define JSON/protobuf-neutral message schema and version negotiation
  fixture; validate bounds and reject unsupported major versions.
- [ ] Implement local session state and snapshot/delta generation without
  sockets; test that all game families map into the common payload.
- [ ] Choose a transport after Android/Linux/Windows and intended console
  toolchains are evaluated. Record any optional library and license in
  `DEPENDENCIES.md`.
- [ ] Implement LAN discovery, short-lived pairing, authenticated encrypted
  connection, peer approval/removal, timeout, and reconnect handling.
- [ ] Build scene-authored host and viewer screens; verify touch, mouse, and
  controller flows on real devices.
- [ ] Test slow networks, interruptions, malformed messages, permission
  denial, host quit, game change, and no-data-sharing defaults.
- [ ] Keep internet relay, remote control, chat, and persistent accounts out
  of scope until a separate product/security decision.

Companion Mode mirrors the host player's in-game handheld/status experience.
Fallout uses a Pip-Boy theme; Elder Scrolls uses a Morrowind or Oblivion theme
matching the loaded game. The screens and shared player data remain the same
across themes.
