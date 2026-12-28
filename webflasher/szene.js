// Belebter Pixel-Hintergrund und Krümels Animationen (Bilder 1:1 aus der Firmware).
(() => {
  const ANIM = { idle: [4, 123, 88, 130], kauen: [8, 135, 94, 130], schlafen: [2, 136, 105, 800],
                 freuen: [8, 166, 134, 130], piepsen: [8, 129, 134, 130], laufen: [8, 125, 91, 90] };
  class Krumel {
    constructor(el) { this.el = el; this.name = ''; this.links = false; }
    zeige(name) {
      if (name === this.name) return;
      this.name = name;
      const [, w, h] = ANIM[name];
      Object.assign(this.el.style, { width: w + 'px', height: h + 'px', backgroundImage: `url(bilder/${name}.png)` });
      this.w = w;
    }
    bild(t) { const [n, w, , ms] = ANIM[this.name]; this.el.style.backgroundPosition = -(Math.floor(t / ms) % n) * w + 'px 0'; }
    ort(x) { this.el.style.transform = `translateX(${Math.round(x)}px)` + (this.links ? ' scaleX(-1)' : ''); }
  }
  for (const n in ANIM) new Image().src = `bilder/${n}.png`;

  const S = 4, c = document.getElementById('szene'), g = c.getContext('2d'), fest = document.createElement('canvas');
  const f = fest.getContext('2d');
  let B, H, boden, sterne, fenster, masten, flieger, halme, schnuppe = null, satellit = -20, rakete = -60;
  let saat;
  const zufall = () => (saat = (saat * 16807) % 2147483647) / 2147483647;
  const zz = (a, b) => Math.floor(a + zufall() * (b - a));
  const FIGUR = {
    pfote: ['.#.#.', '#.#.#', '.###.', '#####', '.###.'], herz: ['.#.#.', '#####', '#####', '.###.', '..#..'],
    plus: ['.#.', '###', '.#.'], gurke: ['.###.', '#o#o#', '##o##', '#o#o#', '.###.'], welle: ['###', '..#', '#.#'],
  };
  const figur = (name, x, y, farbe) => {
    FIGUR[name].forEach((z, j) => [...z].forEach((p, i) => {
      if (p !== '.') { g.fillStyle = p === 'o' ? '#d9ffb0' : farbe; g.fillRect(x + i, y + j, 1, 1); }
    }));
  };

  function bauen() {
    saat = 4711;
    B = c.width = fest.width = Math.ceil(innerWidth / S); H = c.height = fest.height = Math.ceil(innerHeight / S);
    boden = H - 7;
    const v = f.createLinearGradient(0, 0, 0, H);
    v.addColorStop(0, '#070c30'); v.addColorStop(.55, '#0d1c66'); v.addColorStop(1, '#1d55b8');
    f.fillStyle = v; f.fillRect(0, 0, B, H);
    for (let i = 0; i < B * H / 130; i++) {                      // Pixelwolken
      const y = zz(0, H), k = zz(2, 9);
      f.fillStyle = `rgba(${zufall() < .3 ? '90,70,220' : '50,130,255'},${(.03 + zufall() * .11).toFixed(3)})`;
      f.fillRect(zz(0, B / 3) * 3, y - y % 3, k * 2, k);
    }
    fenster = []; masten = [];
    const stadt = (farbe, min, max, br, licht) => {
      for (let x = -4; x < B;) {
        const w = zz(br, br * 2), h = zz(H * min, H * max), y = boden - h;
        f.fillStyle = farbe; f.fillRect(x, y, w, h + 8);
        if (zufall() < .4) f.fillRect(x + 2, y - 3, w - 4, 3);
        if (zufall() < .22 && licht) { f.fillRect(x + (w >> 1), y - 14, 1, 14); f.fillRect(x + (w >> 1) - 2, y - 9, 5, 1); masten.push([x + (w >> 1), y - 14, zufall() * 4000]); }
        for (let fy = y + 4; fy < boden - 3; fy += 5) for (let fx = x + 3; fx < x + w - 3; fx += 4)
          if (zufall() < (licht ? .33 : .2)) fenster.push([fx, fy, licht ? (zufall() < .7 ? '#ffc94d' : '#7fe4ff') : '#2f63c9', zufall() * 9000]);
        x += w + zz(0, 4);
      }
    };
    stadt('#12297d', .22, .5, 12, false);
    const mx = Math.round(B * .9) - 20, my = boden - Math.round(H * .56);          // Riesen-Cardputer als Turm
    f.fillStyle = '#2f6fd6'; f.fillRect(mx - 1, my - 1, 44, H); f.fillStyle = '#0e1d5c'; f.fillRect(mx, my, 42, H);
    f.fillStyle = '#1b47a8'; f.fillRect(mx + 5, my + 6, 32, 20);
    f.fillStyle = '#ffc21a'; f.fillRect(mx + 8, my + 9, 14, 2);
    f.fillStyle = '#6fd0ff'; f.fillRect(mx + 8, my + 13, 22, 2); f.fillRect(mx + 8, my + 17, 17, 2);
    f.fillStyle = '#254f9f'; for (let j = 0; j < 9; j++) for (let i = 0; i < 6; i++) f.fillRect(mx + 5 + i * 6, my + 31 + j * 5, 4, 3);
    stadt('#0a1550', .08, .27, 14, true);
    f.fillStyle = '#0c3a2c'; f.fillRect(0, boden, B, 9);
    f.fillStyle = '#18694a'; f.fillRect(0, boden, B, 1);
    halme = Array.from({ length: Math.ceil(B / 2) }, (_, i) => [i * 2 + zz(0, 2), zz(2, 8), zufall() < .5 ? '#1f8a55' : '#3fc06a', zufall() * 6]);
    sterne = Array.from({ length: Math.ceil(B * H / 420) }, () => [zz(0, B), zz(0, H * .6), zufall() * 6, zufall() < .15]);
    const arten = ['pfote', 'herz', 'plus', 'gurke', 'welle', 'pfote', 'plus'], farben = { pfote: '#ffb52e', herz: '#64c6ff', plus: '#d3f2ff', gurke: '#4fbf4c', welle: '#7fe4ff' };
    flieger = Array.from({ length: Math.max(14, Math.ceil(B / 8)) }, (_, i) => { const a = arten[i % arten.length]; return { a, f: farben[a], x: zz(0, B), y: zz(0, H), v: 1.5 + zufall() * 4, p: zufall() * 6 }; });
  }

  const laeufer = new Krumel(document.getElementById('laeufer')), renner = new Krumel(document.getElementById('renner'));
  const Z = window.Szene = { zustand: 'bereit', anteil: 0, angehalten: matchMedia('(prefers-reduced-motion: reduce)').matches,
    halt(an) { Z.angehalten = an; if (!an) requestAnimationFrame(schleife); } };
  let lx = -130, tun = 'laufen', tunBis = 14000;

  function malen(t, dt) {
    const eilig = Z.zustand === 'flasht', froh = Z.zustand === 'fertig';
    g.drawImage(fest, 0, 0);
    for (const [x, y, p, gross] of sterne) {
      g.globalAlpha = .35 + .6 * Math.abs(Math.sin(t / 900 + p)); g.fillStyle = '#e8f6ff'; g.fillRect(x, y, 1, 1);
      if (gross) { g.globalAlpha *= .5; g.fillRect(x - 1, y, 3, 1); g.fillRect(x, y - 1, 1, 3); }
    }
    g.globalAlpha = 1;
    for (const [x, y, farbe, p] of fenster) if ((t + p) % 9000 > 1400) { g.fillStyle = farbe; g.fillRect(x, y, 2, 2); }
    for (const [x, y, p] of masten) {                            // Funkwellen
      const r = ((t + p) % 2600) / 2600;
      g.globalAlpha = 1 - r; g.fillStyle = '#7fe4ff';
      const rr = 3 + r * 15;
      for (let a = -.8; a <= .8; a += .09) for (const s of [-1, 1]) g.fillRect(Math.round(x + s * Math.cos(a) * rr), Math.round(y + Math.sin(a) * rr), 1, 1);
      g.globalAlpha = 1; g.fillStyle = (t + p) % 1300 < 500 ? '#ff6a5e' : '#7a2a3a'; g.fillRect(x, y - 1, 1, 1);
    }
    satellit += dt * .006; if (satellit > B + 60) satellit = -20;
    const sx = Math.round(satellit), sy = Math.round(H * .1 + Math.sin(satellit / 50) * 5);
    g.fillStyle = '#4f9dff'; g.fillRect(sx - 6, sy, 4, 3); g.fillRect(sx + 4, sy, 4, 3); g.fillStyle = '#e8f6ff'; g.fillRect(sx - 1, sy - 1, 4, 5);
    rakete += dt * (eilig ? .05 : .014); if (rakete > B + 160) rakete = -60;      // Rakete mit Pixelschweif
    const rx = Math.round(rakete), ry = Math.round(H * .42 - rakete * .16);
    for (let i = 0; i < 16; i++) { g.globalAlpha = 1 - i / 16; g.fillStyle = i < 5 ? '#ffc21a' : i < 9 ? '#ff7a3d' : '#7f9be8'; const k = i < 9 ? 2 : 3; g.fillRect(rx - 4 - i * 2, ry + 1 + Math.round(i * .32 + Math.sin(t / 60 + i)), k, k); }
    g.globalAlpha = 1; g.fillStyle = '#fff'; g.fillRect(rx - 3, ry, 9, 4); g.fillStyle = '#ff6a5e'; g.fillRect(rx + 6, ry + 1, 2, 2); g.fillRect(rx - 4, ry - 2, 3, 2); g.fillRect(rx - 4, ry + 4, 3, 2); g.fillStyle = '#2f8bff'; g.fillRect(rx + 2, ry + 1, 2, 2);
    if (!schnuppe && Math.random() < dt / 5000) schnuppe = { x: Math.random() * B, y: Math.random() * H * .25, t: 0 };
    if (schnuppe) {
      schnuppe.t += dt; const w = schnuppe.t * .09;
      for (let i = 0; i < 12; i++) { g.globalAlpha = 1 - i / 12; g.fillStyle = '#fff'; g.fillRect(Math.round(schnuppe.x + w - i), Math.round(schnuppe.y + (w - i) * .5), 1, 1); }
      g.globalAlpha = 1; if (schnuppe.t > 900) schnuppe = null;
    }
    for (const o of flieger) {
      o.y -= o.v * (eilig ? 7 : froh ? 3 : 1) * dt / 1000;
      if (o.y < -8) { o.y = H; o.x = Math.random() * B; }
      const x = Math.round(o.x + Math.sin(t / 1400 + o.p) * 4), y = Math.round(o.y);
      g.globalAlpha = .85; figur(froh && o.a !== 'pfote' ? 'herz' : o.a, x, y, froh && o.a !== 'pfote' ? '#ff7fae' : o.f);
      if (eilig) { g.globalAlpha = .4; g.fillStyle = o.f; g.fillRect(x + 2, y + 6, 1, 7); }
    }
    g.globalAlpha = 1;
    for (const [x, h, farbe, p] of halme) {
      const w = Math.round(Math.sin(t / 800 + p + x / 16)); g.fillStyle = farbe;
      g.fillRect(x, boden - (h >> 1), 1, h >> 1); g.fillRect(x + w, boden - h, 1, h - (h >> 1));
    }

    // Krümel unten auf der Wiese. Beim Installieren rennt er oben auf dem Balken mit.
    const imEinsatz = eilig || froh || Z.zustand === 'fehler';
    laeufer.el.style.visibility = imEinsatz ? 'hidden' : 'visible';
    if (t > tunBis) {
      const naechstes = tun === 'laufen' ? ['kauen', 'idle', 'schlafen', 'kauen'][Math.floor(Math.random() * 4)] : 'laufen';
      tun = naechstes; tunBis = t + (tun === 'laufen' ? 9000 + Math.random() * 9000 : tun === 'schlafen' ? 8000 : 4500);
    }
    if (tun === 'laufen') { lx += (laeufer.links ? -1 : 1) * dt * .055; if (lx > innerWidth - 140) laeufer.links = true; if (lx < 10) laeufer.links = false; }
    laeufer.zeige(tun); laeufer.bild(t); laeufer.ort(lx);
    renner.zeige({ flasht: 'laufen', fertig: 'freuen', fehler: 'piepsen', verbunden: 'idle', verbindet: 'idle' }[Z.zustand] || 'schlafen');
    renner.bild(t);
    renner.ort((froh ? .5 : Z.zustand === 'flasht' ? Z.anteil : 0) * Math.max(0, renner.el.parentElement.clientWidth - renner.w));
  }
  let vorher = 0;
  function schleife(t) {
    if (Z.angehalten) return;
    requestAnimationFrame(schleife);
    if (t - vorher < 40) return;
    const dt = Math.min(100, t - vorher); vorher = t; malen(t, dt);
  }
  Z.neu = () => { if (Z.angehalten) malen(vorher || 1500, 0); };      // auch ohne Bewegung den Zustand zeigen
  addEventListener('resize', () => { bauen(); Z.neu(); });
  bauen(); if (Z.angehalten) lx = 40; malen(1500, 0); requestAnimationFrame(schleife);
})();
