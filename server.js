'use strict';
// Minimal local API server. Ranking scores/order are calculated by the C heap engine.
const http = require('http');
const fs = require('fs');
const path = require('path');
const { spawnSync } = require('child_process');
const os = require('os');
const crypto = require('crypto');

const ROOT = __dirname;
const FRONTEND = path.join(ROOT, 'frontend');
const UPLOADS = path.join(ROOT, 'uploads');
fs.mkdirSync(UPLOADS, { recursive: true });
const SRC = path.join(ROOT, 'src', 'ranking_engine.c');
const IS_WIN = process.platform === 'win32';
const ENGINE = path.join(ROOT, 'src', IS_WIN ? 'ranking_engine.exe' : 'ranking_engine');
const PORT = Number(process.env.PORT || 3000);
const users = [
  { id: 1, name: 'Aarav', initials: 'A', color: 'blue' },
  { id: 2, name: 'Mira', initials: 'M', color: 'pink' },
  { id: 3, name: 'Kabir', initials: 'K', color: 'green' },
  { id: 4, name: 'You', initials: 'Y', color: 'purple' }
];
let logicalTime = 12;
let posts = [
  { id: 0, authorId: 1, content: 'Finally understood how a max-heap can make feed ranking much more efficient. Data structures really click when you build something with them. ✨', likes: 42, timestamp: 2, tags: ['#DSA', '#Learning'] },
  { id: 1, authorId: 2, content: 'Tiny reminder: progress is still progress, even when it feels slow. Keep showing up for the things you care about. 🌱', likes: 31, timestamp: 5, tags: ['#Mindset'] },
  { id: 2, authorId: 3, content: 'Weekend build: a little dashboard to visualize how engagement and freshness can change a ranked feed. What would you add next?', likes: 67, timestamp: 7, tags: ['#BuildInPublic', '#WebDev'] },
  { id: 3, authorId: 4, content: 'Working on a social media feed ranking project using C, a hash table, and a max-heap. Next up: making the interface feel as good as the algorithm.', likes: 18, timestamp: 8, tags: ['#CProgramming', '#Projects'] },
  { id: 4, authorId: 1, content: 'A useful debugging habit: write down the smallest input that reproduces the issue before changing anything. It saves so much time.', likes: 24, timestamp: 10, tags: ['#CodingTips'] },
  { id: 5, authorId: 2, content: 'New week, new things to learn. Today I am exploring how small changes to ranking weights affect what people see first. 📊', likes: 8, timestamp: 11, tags: ['#Algorithms', '#Learning'] }
];
const weights = {
  likes: { likes: 10, recency: 2, label: 'Likes 10 · Recency 2' },
  recent: { likes: 2, recency: 10, label: 'Likes 2 · Recency 10' },
  balanced: { likes: 5, recency: 5, label: 'Likes 5 · Recency 5' }
};

function compileEngine() {
  const args = IS_WIN
    ? ['-std=c11', '-O2', '-Wall', '-Wextra', SRC, '-o', ENGINE, '-lm']
    : ['-std=c11', '-O2', '-Wall', '-Wextra', SRC, '-o', ENGINE, '-lm'];
  const result = spawnSync('gcc', args, { encoding: 'utf8' });
  if (result.error || result.status !== 0) {
    const reason = result.error ? result.error.message : result.stderr;
    throw new Error('Could not compile C ranking engine. Install GCC and retry. ' + reason);
  }
}
function send(res, status, body, type = 'application/json; charset=utf-8') {
  res.writeHead(status, { 'Content-Type': type, 'Cache-Control': 'no-store', 'X-Content-Type-Options': 'nosniff' });
  res.end(type.startsWith('application/json') ? JSON.stringify(body) : body);
}
function readBody(req) {
  return new Promise((resolve, reject) => {
    let data = ''; req.on('data', chunk => { data += chunk; if (data.length > 3 * 1024 * 1024 + 10000) { reject(new Error('Request too large. Image uploads are limited to 2 MB.')); req.destroy(); } });
    req.on('end', () => { try { resolve(JSON.parse(data || '{}')); } catch { reject(new Error('Invalid JSON')); } });
    req.on('error', reject);
  });
}
function rankWithC(viewerId, strategy) {
  const weight = weights[strategy] || weights.balanced;
  const input = `${viewerId} ${weight.likes} ${weight.recency} ${logicalTime} ${posts.length}\n` +
    posts.map(p => `${p.id} ${p.authorId} ${p.likes} ${p.timestamp}`).join('\n') + '\n';
  const result = spawnSync(ENGINE, [], { input, encoding: 'utf8', timeout: 3000 });
  if (result.error || result.status !== 0) throw new Error('C ranking engine failed: ' + (result.error?.message || result.stderr));
  const scores = new Map();
  for (const line of result.stdout.trim().split(/\r?\n/)) {
    if (!line) continue;
    const [id, score] = line.trim().split(/\s+/);
    scores.set(Number(id), Number(score));
  }
  return posts.map(p => ({ ...p, score: scores.get(p.id) ?? 0 }));
}
function staticFile(urlPath, res) {
  const cleanPath = decodeURIComponent(urlPath.split('?')[0]);
  const rel = cleanPath === '/' ? 'index.html' : cleanPath.replace(/^\/+/, '');
  const target = path.resolve(FRONTEND, rel);
  if (!target.startsWith(FRONTEND + path.sep) && target !== path.join(FRONTEND, 'index.html')) return send(res, 403, { error: 'Forbidden' });
  fs.readFile(target, (err, data) => {
    if (err) return send(res, 404, { error: 'File not found' });
    const ext = path.extname(target).toLowerCase();
    const types = { '.html': 'text/html; charset=utf-8', '.css': 'text/css; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.svg': 'image/svg+xml', '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg', '.png': 'image/png', '.webp': 'image/webp', '.gif': 'image/gif' };
    send(res, 200, data, types[ext] || 'application/octet-stream');
  });
}

const server = http.createServer(async (req, res) => {
  try {
    const url = new URL(req.url, `http://${req.headers.host || 'localhost'}`);
    if (req.method === 'GET' && url.pathname === '/api/state') {
      return send(res, 200, { users, count: posts.length, logicalTime });
    }
    if (req.method === 'GET' && url.pathname === '/api/feed') {
      const viewerId = Number(url.searchParams.get('viewer') || 4);
      const strategy = url.searchParams.get('strategy') || 'balanced';
      const sort = url.searchParams.get('sort') || 'rank';
      if (!users.some(u => u.id === viewerId)) return send(res, 400, { error: 'Unknown viewer' });
      let feed = rankWithC(viewerId, strategy);
      if (sort === 'recent') feed.sort((a, b) => b.timestamp - a.timestamp || b.id - a.id);
      else if (sort === 'likes') feed.sort((a, b) => b.likes - a.likes || b.timestamp - a.timestamp);
      return send(res, 200, { posts: feed, users, logicalTime, engine: 'C max-heap ranking engine' });
    }
    if (req.method === 'POST' && url.pathname === '/api/posts') {
      const body = await readBody(req);
      const authorId = Number(body.authorId);
      const content = typeof body.content === 'string' ? body.content.trim() : '';
      if (!users.some(u => u.id === authorId)) return send(res, 400, { error: 'Choose a valid author.' });
      if (!content) return send(res, 400, { error: 'Post content cannot be empty.' });
      if (content.length > 127) return send(res, 400, { error: 'Post must be 127 characters or fewer.' });
      if (posts.length >= 1000) return send(res, 409, { error: 'The 1,000-post limit has been reached.' });
      let imageUrl = null;
      if (body.imageData) {
        if (typeof body.imageData !== 'string') return send(res, 400, { error: 'Invalid image data.' });
        const match = body.imageData.match(/^data:(image\/(?:jpeg|png|webp|gif));base64,([A-Za-z0-9+/]+=*)$/);
        if (!match) return send(res, 400, { error: 'Use a JPG, PNG, WebP, or GIF image.' });
        const imageBuffer = Buffer.from(match[2], 'base64');
        if (!imageBuffer.length || imageBuffer.length > 2 * 1024 * 1024) return send(res, 413, { error: 'Images must be 2 MB or smaller.' });
        const extensionByType = { 'image/jpeg': '.jpg', 'image/png': '.png', 'image/webp': '.webp', 'image/gif': '.gif' };
        const filename = `${Date.now()}-${crypto.randomBytes(6).toString('hex')}${extensionByType[match[1]]}`;
        fs.writeFileSync(path.join(UPLOADS, filename), imageBuffer, { flag: 'wx' });
        imageUrl = `/uploads/${filename}`;
      }
      const post = { id: posts.length ? Math.max(...posts.map(p => p.id)) + 1 : 0, authorId, content, likes: 0, timestamp: ++logicalTime, tags: ['#Community'], imageUrl };
      posts.push(post);
      return send(res, 201, { post });
    }
    const likeMatch = url.pathname.match(/^\/api\/posts\/(\d+)\/like$/);
    if (req.method === 'POST' && likeMatch) {
      const id = Number(likeMatch[1]);
      const post = posts.find(p => p.id === id);
      if (!post) return send(res, 404, { error: 'Post not found.' });
      if (post.likes >= 2147483647) return send(res, 409, { error: 'Like count limit reached.' });
      post.likes++;
      return send(res, 200, { post });
    }
    if (req.method === 'GET' && url.pathname.startsWith('/uploads/')) {
      const filename = path.basename(url.pathname);
      if (!/^[0-9]+-[a-f0-9]+\.(?:jpg|png|webp|gif)$/.test(filename)) return send(res, 400, { error: 'Invalid upload path.' });
      const filePath = path.join(UPLOADS, filename);
      fs.readFile(filePath, (err, data) => {
        if (err) return send(res, 404, { error: 'Image not found.' });
        const ext = path.extname(filename).toLowerCase();
        const mime = { '.jpg': 'image/jpeg', '.png': 'image/png', '.webp': 'image/webp', '.gif': 'image/gif' }[ext];
        send(res, 200, data, mime);
      });
      return;
    }
    if (req.method === 'GET') return staticFile(url.pathname, res);
    return send(res, 405, { error: 'Method not allowed.' });
  } catch (error) {
    return send(res, 500, { error: error.message || 'Unexpected server error.' });
  }
});

try {
  compileEngine();
  server.listen(PORT, '127.0.0.1', () => {
    console.log(`Social Media Feed running at http://127.0.0.1:${PORT}`);
    console.log('Ranking scores and ranked order are computed by the C max-heap engine.');
    console.log('Press Ctrl+C to stop.');
  });
} catch (error) {
  console.error(error.message);
  process.exit(1);
}
