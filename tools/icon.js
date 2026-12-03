#!/usr/bin/env node
// Generates assets/icon.svg (and PNG exports if `sharp` is available).
// Usage: node tools/icon.js
const fs = require('fs');
const path = require('path');

const W = 512, H = 512, CX = 256, CY = 252, R = 152;   // gem radius in px

const norm = v => { const l = Math.hypot(...v); return v.map(c => c / l); };
const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const rotX = (v, a) => [v[0], v[1] * Math.cos(a) - v[2] * Math.sin(a), v[1] * Math.sin(a) + v[2] * Math.cos(a)];
const rotY = (v, a) => [v[0] * Math.cos(a) + v[2] * Math.sin(a), v[1], -v[0] * Math.sin(a) + v[2] * Math.cos(a)];
const rotZ = (v, a) => [v[0] * Math.cos(a) - v[1] * Math.sin(a), v[0] * Math.sin(a) + v[1] * Math.cos(a), v[2]];

// icosahedron
const T = (1 + Math.sqrt(5)) / 2;
let V = [
  [-1, T, 0], [1, T, 0], [-1, -T, 0], [1, -T, 0],
  [0, -1, T], [0, 1, T], [0, -1, -T], [0, 1, -T],
  [T, 0, -1], [T, 0, 1], [-T, 0, -1], [-T, 0, 1],
].map(norm);

const F = [
  [0, 11, 5], [0, 5, 1], [0, 1, 7], [0, 7, 10], [0, 10, 11],
  [1, 5, 9], [5, 11, 4], [11, 10, 2], [10, 7, 6], [7, 1, 8],
  [3, 9, 4], [3, 4, 2], [3, 2, 6], [3, 6, 8], [3, 8, 9],
  [4, 9, 5], [2, 4, 11], [6, 2, 10], [8, 6, 7], [9, 8, 1],
];

// presentation rotation
const RX = -16 * Math.PI / 180, RY = 30 * Math.PI / 180, RZ = 6 * Math.PI / 180;
V = V.map(v => rotZ(rotX(rotY(v, RY), RX), RZ));

const L = norm([-0.42, 0.72, 0.55]);
const proj = v => [CX + v[0] * R, CY - v[1] * R];
const f1 = n => n.toFixed(1);

// classify faces: distance to camera, normal, lit amount
const faces = F.map((f, i) => {
  const [a, b, c] = f.map(k => V[k]);
  const n = norm(cross(sub(b, a), sub(c, a)));
  if (dot(n, a) < 0) n.forEach((_, k) => n[k] = -n[k]);          // outward
  const zavg = (a[2] + b[2] + c[2]) / 3;
  return { i, f, n, zavg, lit: Math.max(0, dot(n, L)), pts: f.map(k => proj(V[k])) };
}).filter(fc => fc.n[2] > 0.02 && fc.zavg > -0.25);

// accents: brightest face = yellow, strongest right-facing = cyan
const byLit = [...faces].sort((a, b) => b.lit - a.lit);
const yellow = byLit[0];
const byRight = [...faces].filter(fc => fc.n[0] > 0.15).sort((a, b) => b.n[0] - a.n[0]);
const cyan = byRight[0] || byLit[1];

const lerpHex = (h1, h2, t) => {
  const p = h => [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16));
  const [a, b] = [p(h1), p(h2)];
  return '#' + a.map((c, i) => Math.round(c + (b[i] - c) * t).toString(16).padStart(2, '0')).join('');
};

const colorFor = fc => {
  if (fc === yellow) return '#E8CE58';
  if (fc === cyan) return '#45C2D3';
  return lerpHex('#2C4650', '#E6F0F2', Math.pow(fc.lit, 0.85));
};

// visible edges
const seen = new Set(), edges = [];
for (const fc of faces) {
  const f = fc.f;
  for (let k = 0; k < 3; k++) {
    const a = f[k], b = f[(k + 1) % 3];
    const key = a < b ? `${a}-${b}` : `${b}-${a}`;
    if (seen.has(key)) continue;
    seen.add(key);
    edges.push([proj(V[a]), proj(V[b])]);
  }
}

const poly = fc => `<polygon points="${fc.pts.map(p => `${f1(p[0])},${f1(p[1])}`).join(' ')}" fill="${colorFor(fc)}"/>`;
const sorted = [...faces].sort((a, b) => a.zavg - b.zavg);

const svg = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512" width="512" height="512" role="img" aria-label="POLYBREAK icon">
  <title>POLYBREAK</title>
  <desc>Faceted icosahedron inside a targeting reticle, on a dark technical grid.</desc>
  <defs>
    <linearGradient id="bg" x1="0" y1="0" x2="0.35" y2="1">
      <stop offset="0" stop-color="#17262F"/>
      <stop offset="0.55" stop-color="#101B22"/>
      <stop offset="1" stop-color="#0A1116"/>
    </linearGradient>
    <radialGradient id="glow" cx="0.5" cy="0.46" r="0.5">
      <stop offset="0" stop-color="#5FD8E0" stop-opacity="0.18"/>
      <stop offset="0.6" stop-color="#5FD8E0" stop-opacity="0.05"/>
      <stop offset="1" stop-color="#5FD8E0" stop-opacity="0"/>
    </radialGradient>
    <clipPath id="round">
      <rect width="512" height="512" rx="104" ry="104"/>
    </clipPath>
  </defs>

  <g clip-path="url(#round)">
    <rect width="512" height="512" fill="url(#bg)"/>

    <g stroke="#5FD8E0" stroke-opacity="0.09" stroke-width="2">
      <path d="M112 0V512M192 0V512M320 0V512M400 0V512"/>
      <path d="M0 144H512M0 256H512M0 368H512"/>
    </g>

    <circle cx="256" cy="252" r="216" fill="url(#glow)"/>

    <g stroke="#5FD8E0" fill="none" stroke-linecap="round">
      <circle cx="256" cy="252" r="190" stroke-opacity="0.30" stroke-width="8"/>
      <g stroke-opacity="0.75" stroke-width="10">
        <path d="M256 14v44"/>
        <path d="M256 446v44"/>
        <path d="M20 252h44"/>
        <path d="M448 252h44"/>
      </g>
    </g>

    <g stroke="#0A1116" stroke-opacity="0.45" stroke-width="3" stroke-linejoin="round">
${sorted.map(fc => '      ' + poly(fc)).join('\n')}
    </g>

    <g fill="none" stroke="#F4FAF9" stroke-opacity="0.92" stroke-width="6.5" stroke-linejoin="round" stroke-linecap="round">
${edges.map(([a, b]) => `      <path d="M${f1(a[0])} ${f1(a[1])}L${f1(b[0])} ${f1(b[1])}"/>`).join('\n')}
    </g>

    <circle cx="256" cy="252" r="8" fill="#F6D968"/>
  </g>
</svg>
`;

const root = path.resolve(__dirname, '..');
fs.mkdirSync(path.join(root, 'assets'), { recursive: true });
fs.writeFileSync(path.join(root, 'assets', 'icon.svg'), svg);
console.log('wrote assets/icon.svg');

(async () => {
  let sharp;
  try { sharp = require('sharp'); } catch { console.log('sharp not installed, PNG export skipped'); return; }
  const src = path.join(root, 'assets', 'icon.svg');
  await sharp(src).resize(512, 512).png().toFile(path.join(root, 'assets', 'icon.png'));
  await sharp(src).resize(128, 128).png().toFile(path.join(root, 'assets', 'icon-128.png'));
  console.log('wrote assets/icon.png, assets/icon-128.png');
})();
