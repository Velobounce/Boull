# Boull Presence

Serviço da Party: https://boull-presence.veeloo455.workers.dev

## Deploy

Node.js 22.12+ e conta Cloudflare.

```powershell
npm ci
npm test
npm run check
npx wrangler login --scopes account:read user:read workers_scripts:write
npm run deploy
```

Rotas: `GET /health`, `POST /v1/presence` e `DELETE /v1/presence`.
Heartbeat: 15 segundos. Expiração: 45 segundos.
