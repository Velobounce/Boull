import { DurableObject } from 'cloudflare:workers';
import { Registry, validatePresence, TTL_SECONDS, HEARTBEAT_SECONDS } from './registry.mjs';

export class PresenceRegistry extends DurableObject {
  constructor(ctx, env) {
    super(ctx, env);
    this.registry = new Registry(ctx.storage.sql);
  }
  heartbeat(id, body) { return this.registry.heartbeat(id, body); }
  leave(id) { return this.registry.leave(id); }
  health() { return { status: 'ok', service: 'boull-presence', protocol: 1 }; }
}

function reply(status, body) {
  return Response.json(body, { status, headers: { 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' } });
}

export async function handle(request, env) {
  const path = new URL(request.url).pathname;
  if (!env.PRESENCE) return reply(503, { error: 'Presence storage not configured' });
  if (request.method === 'GET' && (path === '/' || path === '/health')) {
    const health = await env.PRESENCE.getByName('registry-v1').health();
    return reply(200, { ...health, heartbeat_seconds: HEARTBEAT_SECONDS, ttl_seconds: TTL_SECONDS });
  }
  if (path !== '/v1/presence') return reply(404, { error: 'Not found' });
  if (!['POST', 'DELETE'].includes(request.method)) return reply(405, { error: 'Method not allowed' });
  const token = request.headers.get('Authorization')?.match(/^Bearer ([a-f0-9]{64})$/)?.[1];
  if (!token) return reply(401, { error: 'Invalid session token' });
  const bytes = await crypto.subtle.digest('SHA-256', new TextEncoder().encode(token));
  const id = [...new Uint8Array(bytes)].map(n => n.toString(16).padStart(2, '0')).join('');
  let body;
  if (request.method === 'POST') {
    const size = request.headers.get('Content-Length');
    if (size && (!/^\d+$/.test(size) || Number(size) > 2048)) return reply(413, { error: 'Body too large' });
    const reader = request.body?.getReader();
    if (!reader) return reply(400, { error: 'Missing body' });
    const chunks = []; let total = 0;
    for (;;) {
      const part = await reader.read();
      if (part.done) break;
      total += part.value.byteLength;
      if (total > 2048) { await reader.cancel(); return reply(413, { error: 'Body too large' }); }
      chunks.push(part.value);
    }
    try {
      const buffer = new Uint8Array(total); let offset = 0;
      for (const chunk of chunks) { buffer.set(chunk, offset); offset += chunk.byteLength; }
      body = validatePresence(JSON.parse(new TextDecoder('utf-8', { fatal: true }).decode(buffer)));
    } catch { return reply(400, { error: 'Invalid presence' }); }
  }
  const registry = env.PRESENCE.getByName('registry-v1');
  const result = request.method === 'DELETE' ? await registry.leave(id) : await registry.heartbeat(id, body);
  const { status, ...data } = result;
  return reply(status, data);
}

export default {
  async fetch(request, env) {
    try { return await handle(request, env); }
    catch { return reply(503, { error: 'Presence service unavailable' }); }
  }
};
