# Boull Party

Since 0.2.13 the Party tab is hidden from ImGui and presence is enabled by default. The render indicators remain automatic. Advanced settings are in `%LOCALAPPDATA%\Boull\presence.json`; set `"enabled": false` there and restart Minecraft to disable presence. An explicitly saved false value is respected on upgrades. No Minecraft password or access token is stored there.

The relay is already deployed at `https://boull-presence.veeloo455.workers.dev`. The executable uses that endpoint by default. All participants need a Boull build with this feature and presence enabled; an old executable cannot announce itself.

## What the list means

The client reads its actual in-game GameProfile name, multiplayer server address and loaded world player list. It announces its name, client label and AutoClicker enabled state. An ephemeral random session secret identifies the presence session independently of the account's premium/offline UUID. Peers do not receive that secret.

The renderer intersects the relay response with names in the loaded player list. The hidden diagnostic list follows the same rule. **AutoClicker ON** means the module is enabled, not that a remote hit or mouse event was verified. **Connected** means the other Boull session is online with its AutoClicker disabled. Names and activity are reported by other clients; this does not authenticate Minecraft accounts or prove genuine Boull binaries.

Names work the same for original and offline accounts. Names changed by the server or duplicate offline names can make identification ambiguous. Players on unrelated servers are isolated by a hash of the normalized host and port. Different hostname aliases for the same server are not automatically unified. The hash does not prevent guessing a public server address. Only the first 256 loaded players and up to 256 returned peers are considered.

## Timing and lifecycle

- Game state is sampled once per second on the existing JNI-attached runtime thread.
- HTTPS requests run on a separate worker thread with bounded request sizes and operation timeouts.
- Heartbeats run every 15 seconds. Entries expire on the service after 45 seconds without a heartbeat.
- Leaving a world, disabling presence, changing server or unloading clears the local list; explicit leave is attempted by the network worker. A failed leave expires on the server.
- If game fields cannot be validated, the feature stays unavailable rather than announcing a guessed name/server. Offline presence or a failed request does not stop AutoClicker.

## Mappings

`src/presence_game.inc` contains the server and world-list field profiles. Normal/Notch fields were checked against installed 1.8.9 artifacts and the existing mapper. CheatBreaker names come from the supplied `mappings.tiny`. CMClient fields were derived from `iE`, `nz` and `Rw` in build `2.8.16/d306514/beta` (same JAR identity as `src/cmclient_mapping.inc`).

The GameProfile getter is resolved by its exact `()Lcom/mojang/authlib/GameProfile;` descriptor through JVMTI and checked against the declaring player base. It does not depend on an invented obfuscated getter name. All accessed fields are resolved by name and descriptor before use.

## Verification

`BoullPresenceTest.exe` tests hashing and server normalization without network access. Run `BoullPresenceTest.exe --online` explicitly to exercise two native WinHTTP workers against the public relay and confirm peer discovery, activity and disconnect cleanup. The JVM mapping suite covers presence extraction in all four field profiles, offline names and world exit. These checks do not replace a two-player Minecraft test.

Build 0.2.10 passed all native regression tests and the four-profile JVM snapshot suite. The native HTTPS worker test against the public relay confirmed peer discovery, activity, room switching and disconnect cleanup. A two-player Minecraft test is still required.

## Name and Tab indicator (0.2.12)

The provided `cabeca.png` is embedded as a transparent 16x16 colored icon. It is appended on the right of recognized Party names in ordinary Minecraft name labels and the player Tab overlay. The local player also receives the Tab indicator while presence is connected. No extra image file or resource pack is distributed, and no extra toggle is required.

This decorates local render arguments, not real nicknames, scoreboard membership or chat messages. Font-width calculations reserve the glyph's width so the Tab layout and label centering account for the image. Formatting codes and bracketed rank/team tags are handled. The existing Party membership, expiry and loaded-player filtering determine who gets the indicator.

The implementation uses a free private Unicode page in the game's FontRenderer and a game-managed DynamicTexture. `src/party_classfile.hpp` adds an eight-byte Java bridge preamble to the validated font draw/width methods using JVMTI retransformation. Branch alignment, exception ranges, stack maps and debug offsets are relocated; unsupported Code attributes are rejected. The image is initialized on the rendering thread. The JVM must permit class retransformation; failure is shown as **Party icon** status without disabling Party or AutoClicker.

Unload restores the font class and glyph/page data, unregisters the native bridge and schedules texture deletion on Minecraft's task queue using an independent Java Runnable. If the font instrumentation cannot be detached, the runtime stays resident instead of freeing code still reachable by the JVM. In that exceptional case, restart Minecraft before reloading Boull.

The four field/render profiles cover normal, Notch, CheatBreaker and CMClient mappings. A client modification that replaces the mapped font or Tab implementation can need a separate render integration. `BoullPartyClassTest` accepts four FontRenderer class files in that profile order and checks the transformer against actual artifacts. The JVM fixture exercises name-label and Tab decoration, extra width, filtering, no chat decoration and cleanup. These tests do not establish final appearance in a live client.

Image bytes and Java 8 helper bytecode are checked into `src/assets/party_badge.hpp`; the transparent icon is also in `src/assets/party_badge.png`. Java helper sources are in `src/java/boull`. Their only runtime dependencies are the JDK and the existing Minecraft texture/font APIs.
