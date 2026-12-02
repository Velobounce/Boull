# Boull Presence

Public service: https://boull-presence.veeloo455.workers.dev

This service is deployed independently of the Boull executable. The native Boull Party integration now connects to this endpoint; see ../../docs/BOULL-PARTY.md. Two-session native HTTPS tests passed; two-player Minecraft verification remains pending.

## Protocol 1

- `GET /health`: checks the Worker and its Durable Object binding.
- `POST /v1/presence`: publishes a session and returns other sessions with the same server key.
- `DELETE /v1/presence`: removes the current session immediately.

POST and DELETE use `Authorization: Bearer <64 lowercase hexadecimal characters>`. Each game session generates a cryptographically random 32-byte secret; it must not use a Minecraft access token. The service stores the SHA-256 of this secret as the public session identifier.

POST accepts exactly these JSON fields:

```json
{
  "server": "<SHA-256 of the canonical multiplayer endpoint>",
  "name": "PlayerName",
  "client": "Silent",
  "active": false
}
```

Allowed client labels: Lunar, Badlion, Silent, CheatBreaker, CMClient, Minecraft. Account premium/offline status and UUID are not required. Player names are self-reported, not verified Minecraft account identities. The game client must intersect returned names with loaded players; a shared server endpoint alone does not establish the same world or dimension. Hashing endpoints does not establish an identity or prevent guessing a public endpoint.

Heartbeat every 15 seconds; entries expire after 45 seconds. A session can leave or move between servers. Limits: 4,096 active sessions globally, 256 returned peers, 2,048 request-body bytes, and at most one heartbeat per session per four seconds. No public endpoint enumerates all users. No account credentials, raw server endpoint, or peer IP address is included in the protocol. Session tokens protect the ownership of presence records; they do not prove that a peer is running an authentic Boull build.

## Deploy

Node.js 22.12+; Wrangler is pinned in package-lock.json.

```powershell
npm ci
npm test
npm run check
npx wrangler login --scopes account:read user:read workers_scripts:write
npm run deploy
```

Wrangler registers the SQLite-backed `PresenceRegistry` Durable Object and binds it as `PRESENCE`. No custom domain or separate VPS is required. Keep the account on Workers Free unless a paid upgrade is deliberately approved. Free-plan request, compute and SQLite limits still apply; this is not an unlimited relay.

## Verification

Registry tests exercise server isolation, cross-client membership without account UUIDs, explicit leave, expiration, activity flags, throttling and input validation using SQLite. After deployment, online tests also verified the public HTTPS endpoint, the actual Durable Object, two sessions in one room, another isolated room, explicit leave and removal after the 45-second TTL. Test sessions were removed afterward. This does not establish game-side integration.
