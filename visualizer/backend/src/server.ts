import { createReadStream } from 'node:fs';
import { access } from 'node:fs/promises';
import { createServer, type IncomingMessage, type ServerResponse } from 'node:http';
import { basename } from 'node:path';
import { URL } from 'node:url';
import { parseSimulationRequest } from './request.ts';
import { sessions, simulatorPath } from './session.ts';

const port = Number(process.env.PORT ?? 8787);
const host = process.env.HOST ?? '127.0.0.1';

function json(response: ServerResponse, status: number, body: unknown): void {
  response.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Access-Control-Allow-Origin': '*',
    'Cache-Control': 'no-store',
  });
  response.end(JSON.stringify(body));
}

async function readJson(request: IncomingMessage): Promise<unknown> {
  let body = '';
  for await (const chunk of request) {
    body += String(chunk);
    if (body.length > 65_536) throw new Error('request body exceeds 64 KiB');
  }
  try {
    return JSON.parse(body);
  } catch {
    throw new Error('request body is not valid JSON');
  }
}

function sessionId(pathname: string, suffix = ''): string | null {
  const pattern = suffix.length > 0
    ? new RegExp(`^/api/simulations/([^/]+)/${suffix}$`, 'u')
    : /^\/api\/simulations\/([^/]+)$/u;
  return pattern.exec(pathname)?.[1] ?? null;
}

const server = createServer(async (request, response) => {
  response.setHeader('Access-Control-Allow-Origin', '*');
  response.setHeader('Access-Control-Allow-Headers', 'Content-Type');
  response.setHeader('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
  if (request.method === 'OPTIONS') {
    response.writeHead(204);
    response.end();
    return;
  }
  const url = new URL(request.url ?? '/', `http://${request.headers.host ?? 'localhost'}`);
  try {
    if (request.method === 'GET' && url.pathname === '/api/health') {
      let available = true;
      try { await access(simulatorPath); } catch { available = false; }
      json(response, available ? 200 : 503, {
        status: available ? 'ready' : 'simulator_unavailable',
        simulator_available: available,
        protocol_version: 1,
      });
      return;
    }
    if (request.method === 'POST' && url.pathname === '/api/simulations') {
      const session = sessions.create(parseSimulationRequest(await readJson(request)));
      json(response, 202, session.view());
      return;
    }
    const eventsId = sessionId(url.pathname, 'events');
    if (request.method === 'GET' && eventsId) {
      const session = sessions.get(eventsId);
      if (!session) { json(response, 404, { error: 'simulation session not found' }); return; }
      response.writeHead(200, {
        'Content-Type': 'text/event-stream; charset=utf-8',
        'Cache-Control': 'no-cache, no-transform',
        Connection: 'keep-alive',
        'Access-Control-Allow-Origin': '*',
      });
      const detach = session.attachSse(response);
      const heartbeat = setInterval(() => response.write(': heartbeat\n\n'), 15_000);
      request.on('close', () => { clearInterval(heartbeat); detach(); });
      return;
    }
    const downloadId = sessionId(url.pathname, 'events\\.jsonl');
    if (request.method === 'GET' && downloadId) {
      const session = sessions.get(downloadId);
      if (!session) { json(response, 404, { error: 'simulation session not found' }); return; }
      if (session.status !== 'complete') { json(response, 409, { error: 'simulation is not complete' }); return; }
      response.writeHead(200, {
        'Content-Type': 'application/x-ndjson',
        'Content-Disposition': `attachment; filename="${basename(session.rawEventPath)}"`,
        'Access-Control-Allow-Origin': '*',
      });
      createReadStream(session.rawEventPath).pipe(response);
      return;
    }
    const id = sessionId(url.pathname);
    if (request.method === 'GET' && id) {
      const session = sessions.get(id);
      if (!session) { json(response, 404, { error: 'simulation session not found' }); return; }
      json(response, 200, session.view());
      return;
    }
    json(response, 404, { error: 'route not found' });
  } catch (error) {
    json(response, 400, { error: error instanceof Error ? error.message : String(error) });
  }
});

server.listen(port, host, () => {
  process.stdout.write(`AHCI bridge listening on http://${host}:${port}\n`);
});
