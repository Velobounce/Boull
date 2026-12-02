export const TTL_SECONDS = 45;
export const HEARTBEAT_SECONDS = 15;
const hex = /^[a-f0-9]{64}$/;
const name = /^[A-Za-z0-9_]{1,16}$/;
const clients = new Set(['Lunar', 'Badlion', 'Silent', 'CheatBreaker', 'CMClient', 'Minecraft']);

export function validatePresence(body) {
  if (!body || typeof body !== 'object' || Array.isArray(body) ||
      Object.keys(body).sort().join(',') !== 'active,client,name,server' ||
      typeof body.server !== 'string' || !hex.test(body.server) ||
      typeof body.name !== 'string' || !name.test(body.name) ||
      !clients.has(body.client) || typeof body.active !== 'boolean') {
    throw new TypeError('Invalid presence');
  }
  return body;
}

export class Registry {
  constructor(sql, clock = Date.now) {
    this.sql = sql;
    this.clock = clock;
    sql.exec(`CREATE TABLE IF NOT EXISTS presence (
      id TEXT PRIMARY KEY, server TEXT NOT NULL, name TEXT NOT NULL,
      client TEXT NOT NULL, active INTEGER NOT NULL,
      seen INTEGER NOT NULL, expires INTEGER NOT NULL
    )`);
    sql.exec('CREATE INDEX IF NOT EXISTS presence_server ON presence(server, expires)');
    sql.exec('CREATE INDEX IF NOT EXISTS presence_expiry ON presence(expires)');
  }

  heartbeat(id, body) {
    if (!hex.test(id)) throw new TypeError('Invalid session');
    validatePresence(body);
    const now = this.clock();
    // Only delete expired rows; never return them even before this cleanup.
    this.sql.exec('DELETE FROM presence WHERE expires <= ?', now);
    const old = [...this.sql.exec('SELECT seen FROM presence WHERE id = ?', id)][0];
    if (old && now - old.seen < 4000) return { status: 429, error: 'Slow down' };
    if (!old && [...this.sql.exec('SELECT COUNT(*) AS n FROM presence')][0].n >= 4096) {
      return { status: 503, error: 'Presence capacity reached' };
    }
    this.sql.exec(`INSERT INTO presence(id, server, name, client, active, seen, expires)
      VALUES (?, ?, ?, ?, ?, ?, ?)
      ON CONFLICT(id) DO UPDATE SET server=excluded.server, name=excluded.name,
      client=excluded.client, active=excluded.active, seen=excluded.seen, expires=excluded.expires`,
    id, body.server, body.name, body.client, Number(body.active), now, now + TTL_SECONDS * 1000);
    const rows = [...this.sql.exec(`SELECT id, name, client, active FROM presence
      WHERE server = ? AND id != ? AND expires > ? ORDER BY name, id LIMIT 257`, body.server, id, now)];
    return { status: 200, peers: rows.slice(0, 256).map(p => ({ ...p, active: Boolean(p.active) })),
      truncated: rows.length > 256, ttl_seconds: TTL_SECONDS, heartbeat_seconds: HEARTBEAT_SECONDS };
  }

  leave(id) {
    if (!hex.test(id)) throw new TypeError('Invalid session');
    this.sql.exec('DELETE FROM presence WHERE id = ?', id);
    return { status: 200, left: true };
  }
}
