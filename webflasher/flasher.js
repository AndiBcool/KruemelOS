// KrümelOS Web-Flasher. Schreibt das Voll-Image über Web Serial (esptool-js von Espressif).
const $ = id => document.getElementById(id);
const DEMO = new URLSearchParams(location.search).has('demo');
const NVS_VON = 0x9000, NVS_BIS = 0xE000;      // Einstellungen: bleiben beim Update unberührt

const EN = {
  github: 'KrümelOS on GitHub', ruhe: 'Pause background', ueInst: 'Install the firmware',
  s1: 'Connect the Cardputer by USB', s1t: 'Use a data cable, not a charge-only cable. Leave the SD card in the device.',
  s2: 'Connect to it', s2t: 'Pick “USB JTAG/serial” in the browser window.', verbinden: 'Connect Cardputer',
  s3: 'Choose how to install', behalten: 'Keep settings', behaltenT: 'For updates. Krümel keeps his level.',
  neu: 'Start fresh', neuT: 'Erases all internal memory.',
  s4: 'Install KrümelOS', istAdv: 'The connected device is a Cardputer <b>ADV</b>. I understand that its current firmware will be replaced, including a launcher.',
  installieren: 'Install now', ueVerb: 'Connection to the Cardputer', trennen: 'Disconnect', ueHilfe: 'Good to know',
  h1: 'Will Krümel keep his progress?', h1t: 'With “Keep settings”, yes. With “Start fresh”, KrümelOS restores the last state from the SD card. To prepare, open Settings on the device, leave with ESC, and keep the card in for the first start. Wi-Fi logins and the web password are not restored.',
  h2: 'I use the launcher. What now?', h2t: 'This page would replace the launcher. To keep it, install the launcher file from the <a href="https://github.com/AndiBcool/KruemelOS/releases" target="_blank" rel="noopener">release page</a> using the SD card.',
  h3: 'The Cardputer is not found', h3t: 'Close other programs that use the port and try another cable. If that does not help: turn the Cardputer off, hold G0, plug in USB, release G0 and connect again. After installing, turn it off and on once.',
  h4: 'Technical log', fuss1: 'KrümelOS is a private project and not an official M5Stack product.',
  fuss2: 'Flashing runs directly from your browser, your device data is not transmitted. Flash library: esptool-js by Espressif (Apache-2.0).',
};
const DE = {};
document.querySelectorAll('[data-t]').forEach(e => DE[e.dataset.t] = e.innerHTML);
let sprache = localStorage.getItem('sprache') || (navigator.language.startsWith('de') ? 'de' : 'en');
const T = (de, en) => sprache === 'de' ? de : en;

let zustand = 'bereit', lader = null, transport = null, anschluss = null, firmware = null, geraet = '', fehler = null, loescht = false, prozent = 0, serielle = true;

const VERB = {
  bereit:    () => [T('Noch nicht verbunden', 'Not connected yet'), T('Stecke den Cardputer an und klicke auf „Cardputer verbinden“.', 'Plug in the Cardputer and click “Connect Cardputer”.')],
  verbindet: () => [T('Verbinde …', 'Connecting …'), T('Das dauert ein paar Sekunden.', 'This takes a few seconds.')],
  verbunden: () => [T('Gerät gefunden!', 'Device found!'), geraet],
  flasht:    () => [T('Verbunden', 'Connected'), T('Bitte das Kabel nicht abziehen.', 'Please do not unplug the cable.')],
  fertig:    () => [T('Alles erledigt', 'All done'), T('Du kannst das Kabel jetzt abziehen.', 'You can unplug the cable now.')],
  fehler:    () => [T('Verbindung beendet', 'Connection closed'), T('Du kannst es noch einmal versuchen.', 'You can try again.')],
};
const LAUF = {
  bereit:    () => [T('Krümel schläft noch', 'Krümel is still asleep'), T('Er wacht auf, sobald der Cardputer verbunden ist.', 'He wakes up once the Cardputer is connected.')],
  verbindet: () => [T('Krümel ist wach', 'Krümel is awake'), ''],
  verbunden: () => [T('Bereit zum Installieren', 'Ready to install'), T('Prüfe links die Auswahl und starte dann.', 'Check your choice, then start.')],
  flasht:    () => loescht ? [T('Speicher wird gelöscht …', 'Erasing memory …'), T('Das kann eine Minute dauern. Bitte nicht abziehen.', 'This can take a minute. Please do not unplug.')]
                           : [T('KrümelOS wird installiert …', 'Installing KrümelOS …'), T('Bitte nicht abziehen und diese Seite offen lassen.', 'Please do not unplug, and keep this page open.')],
  fertig:    () => [T('Installation erfolgreich!', 'Installation complete!'), T('KrümelOS ist einsatzbereit. Bleibt der Bildschirm dunkel, den Cardputer einmal aus- und wieder einschalten.', 'KrümelOS is ready. If the screen stays dark, turn the Cardputer off and on once.')],
  fehler:    () => fehler ? fehler() : ['', ''],
};
// Krümel spricht wie auf dem Gerät immer Deutsch.
const SPRUCH = { bereit: ['Steck mich an, ich bin neugierig!', 'Erst Kabel, dann Gurke!'], verbindet: ['Hallo? Ist da jemand?'], verbunden: ['Ich seh dich! Quiek!'],
  flasht: ['Ich renn ja schon!'], fertig: ['Geschafft! Jetzt eine Gurke!'], fehler: ['Oh nein … nochmal?'] };

function anzeigen() {
  document.body.dataset.zustand = zustand;
  Szene.zustand = zustand; Szene.anteil = prozent / 100; Szene.neu();
  const [vt, vx] = VERB[zustand](), [lt, lx] = LAUF[zustand]();
  setz('vTitel', vt); setz('vText', vx); setz('lTitel', lt); setz('lText', lx);
  $('kLauf').classList.toggle('loescht', zustand === 'flasht' && loescht);
  $('fuellung').style.width = prozent + '%';
  setz('prozent', loescht && zustand === 'flasht' ? '…' : prozent + ' %');
  $('balken').setAttribute('aria-valuenow', prozent);
  const beschaeftigt = zustand === 'verbindet' || zustand === 'flasht';
  $('verbinden').disabled = !serielle || beschaeftigt || zustand === 'verbunden';
  $('installieren').disabled = zustand !== 'verbunden' || !$('istAdv').checked || !firmware;
  document.querySelectorAll('[name=art], #istAdv').forEach(e => e.disabled = zustand === 'flasht');
  $('trennen').hidden = zustand !== 'verbunden';
  const stufe = { bereit: 1, fehler: 1, verbindet: 2, verbunden: $('istAdv').checked ? 4 : 3, flasht: 4, fertig: 5 }[zustand];
  for (let i = 1; i <= 4; i++) { $('s' + i).className = i < stufe ? 'fertig' : i === stufe || (stufe === 1 && i === 2) ? 'dran' : ''; }
}
function setz(id, text) { if ($(id).textContent !== text) $(id).textContent = text; }
function wechsel(z) { zustand = z; const s = SPRUCH[z]; $('spruch').textContent = s[Math.floor(Math.random() * s.length)]; anzeigen(); }
function sprachen(s) {
  sprache = s; document.documentElement.lang = s;
  document.querySelectorAll('[data-t]').forEach(e => e.innerHTML = (s === 'de' ? DE : EN)[e.dataset.t]);
  document.querySelectorAll('[data-sprache]').forEach(b => b.setAttribute('aria-pressed', b.dataset.sprache === s));
  document.title = T('KrümelOS Web-Flasher für den Cardputer ADV', 'KrümelOS web flasher for the Cardputer ADV');
  hinweisZeigen(); ruheText(); anzeigen();
}
function hinweisZeigen() {
  const h = $('hinweis');
  const text = DEMO ? T('Vorführung: Es wird nichts verbunden und nichts geflasht.', 'Demo: nothing is connected or flashed.')
    : !serielle ? T('Dieser Browser kann den Cardputer nicht direkt ansprechen. Öffne die Seite bitte an einem Computer mit Chrome oder Edge.', 'This browser cannot talk to the Cardputer directly. Please open this page on a computer with Chrome or Edge.')
    : firmware === null ? T('Die Firmware-Datei fehlt gerade auf dem Server. Bitte versuche es später noch einmal.', 'The firmware file is currently missing on the server. Please try again later.') : '';
  h.textContent = text; h.hidden = !text;
}
function ruheText() { $('ruhe').textContent = Szene.angehalten ? T('Hintergrund bewegen', 'Animate background') : T('Hintergrund anhalten', 'Pause background'); }

const log = {
  clean() {}, write(s) { this.writeLine(s); },
  writeLine(s) { if (/MAC/i.test(s)) return; const p = $('protokoll'); p.textContent = (p.textContent + s + '\n').slice(-20000); p.scrollTop = p.scrollHeight; },
};
const warte = ms => new Promise(r => setTimeout(r, ms));

// Cardputer nach der Installation neu starten. after('hard_reset') der Bibliothek gibt die
// Reset-Leitung nur frei, ohne sie vorher zu ziehen: Der Bildschirm blieb dunkel.
async function neuStarten(l, t) {
  // Wurde der Lademodus mit der Taste G0 gestartet? Dann hilft nur der Watchdog (wie bei esptool).
  let perTaste = false;
  try { perTaste = !(await l.readReg(0x60004038) & 8) && !(await l.readReg(0x6000812C) & 1); } catch (e) { log.writeLine('Reset: ' + e); }
  if (perTaste) {
    await l.writeReg(0x600080B0, 0x50D83AA1);      // Schreibschutz auf
    await l.writeReg(0x6000809C, 2000);            // Wartezeit
    await l.writeReg(0x60008098, 0xD0000102);      // ganzen Chip zurücksetzen
    await l.writeReg(0x600080B0, 0);
    return warte(500);
  }
  await t.setDTR(false);                           // normal starten, nicht in den Lademodus
  await t.setRTS(true); await warte(100);
  await t.setRTS(false);
}

async function schliessen(neustart) {
  const l = lader, t = transport; lader = transport = anschluss = null;
  try { if (l && neustart) await neuStarten(l, t); } catch (e) { log.writeLine('Reset: ' + e); }
  try { if (t) await t.disconnect(); } catch (e) { log.writeLine('Trennen: ' + e); }
}
class Absage extends Error { constructor(f) { super(f()[0]); this.zeigen = f; } }

async function verbinden() {
  let port;
  if (!DEMO) {
    try { port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] }); }
    catch (e) {
      if (e.name === 'NotFoundError') { $('hKlappt').open = true; return; }     // nichts ausgewählt
      throw e;
    }
  }
  prozent = 0; loescht = false; wechsel('verbindet');
  if (DEMO) { await warte(1200); geraet = 'ESP32-S3 · 8 MB Flash'; return wechsel('verbunden'); }
  const { ESPLoader, Transport } = await import('esptool-js');
  anschluss = port; transport = new Transport(port, false);
  lader = new ESPLoader({ transport, baudrate: 460800, terminal: log, debugLogging: false });
  await lader.main();
  const chip = lader.chip.CHIP_NAME, groesse = await lader.detectFlashSize();
  if (chip !== 'ESP32-S3' || groesse !== '8MB') throw new Absage(() => [T('Das ist kein Cardputer ADV', 'This is not a Cardputer ADV'),
    T(`Gefunden: ${chip} mit ${groesse || 'unbekanntem'} Flash. Nötig ist ein ESP32-S3 mit 8 MB. Es wurde nichts verändert.`, `Found: ${chip} with ${groesse || 'unknown'} flash. An ESP32-S3 with 8 MB is required. Nothing was changed.`)]);
  geraet = `${chip} · 8 MB Flash`;
  wechsel('verbunden');
}

async function laden() {
  const a = await fetch(firmware.datei, { cache: 'no-cache' });
  const d = a.ok ? new Uint8Array(await a.arrayBuffer()) : new Uint8Array();
  const summe = [...new Uint8Array(await crypto.subtle.digest('SHA-256', d))].map(b => b.toString(16).padStart(2, '0')).join('');
  if (d.length !== firmware.groesse || summe !== firmware.sha256) throw new Absage(() => [T('Firmware-Datei ist beschädigt', 'Firmware file is damaged'),
    T('Die Prüfsumme stimmt nicht. Lade die Seite neu und versuche es noch einmal. Es wurde nichts verändert.', 'The checksum does not match. Reload the page and try again. Nothing was changed.')]);
  return d;
}
async function installieren() {
  const neu = document.querySelector('[name=art]:checked').value === 'neu';
  prozent = 0; loescht = false; wechsel('flasht');
  if (DEMO) {
    if (neu) { loescht = true; anzeigen(); await warte(2500); loescht = false; }
    while (prozent < 100) { await warte(80); prozent++; anzeigen(); }
    return wechsel('fertig');
  }
  const d = await laden();
  if (neu) { loescht = true; anzeigen(); await lader.eraseFlash(); loescht = false; anzeigen(); }
  // Beim Update den Bereich mit den Einstellungen auslassen, sonst alles am Stück.
  const teile = neu ? [{ data: d, address: 0 }] : [{ data: d.slice(0, NVS_VON), address: 0 }, { data: d.slice(NVS_BIS), address: NVS_BIS }];
  const summe = teile.reduce((s, t) => s + t.data.length, 0);
  await lader.writeFlash({ fileArray: teile, flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep', eraseAll: false, compress: true,
    reportProgress(i, fertig, gesamt) {
      const davor = teile.slice(0, i).reduce((s, t) => s + t.data.length, 0);
      const p = Math.min(99, Math.floor((davor + fertig / gesamt * teile[i].data.length) / summe * 100));
      if (p !== prozent) { prozent = p; anzeigen(); }
    } });
  await schliessen(true);
  prozent = 100; wechsel('fertig');
}
async function gefuehrt(aufgabe) {
  try { await aufgabe(); }
  catch (e) {
    const beimFlashen = zustand === 'flasht';
    log.writeLine('Fehler: ' + (e?.message || e));
    fehler = e.zeigen || (beimFlashen
      ? () => [T('Installation abgebrochen', 'Installation interrupted'), T('Der Cardputer startet jetzt vielleicht nicht. Das lässt sich beheben: neu verbinden und noch einmal installieren. Klappt das nicht, hilft „Der Cardputer wird nicht gefunden“ unten.', 'The Cardputer may not start now. This can be fixed: reconnect and install again. If that fails, see “The Cardputer is not found” below.')]
      : () => [T('Verbindung hat nicht geklappt', 'Could not connect'), T('Oft benutzt noch ein anderes Programm den Anschluss. Tipps stehen unten bei „Der Cardputer wird nicht gefunden“.', 'Another program may still be using the port. See “The Cardputer is not found” below.')]);
    await schliessen(!beimFlashen || !!e.zeigen);      // nichts geschrieben: normal neu starten
    loescht = false; wechsel('fehler'); if (!e.zeigen) $('hKlappt').open = true;
  }
}

$('verbinden').onclick = () => gefuehrt(verbinden);
$('installieren').onclick = () => gefuehrt(installieren);
$('trennen').onclick = async () => { await schliessen(true); wechsel('bereit'); };
$('istAdv').onchange = anzeigen;
$('ruhe').onclick = () => { Szene.halt(!Szene.angehalten); $('ruhe').setAttribute('aria-pressed', Szene.angehalten); ruheText(); };
document.querySelectorAll('[data-sprache]').forEach(b => b.onclick = () => { localStorage.setItem('sprache', b.dataset.sprache); sprachen(b.dataset.sprache); });
addEventListener('beforeunload', e => { if (zustand === 'flasht') e.preventDefault(); });
serielle = DEMO || 'serial' in navigator;
navigator.serial?.addEventListener('disconnect', e => { if (zustand === 'verbunden' && e.target === anschluss) { schliessen(false); wechsel('bereit'); } });

try {
  const a = await fetch('firmware/versionen.json', { cache: 'no-cache' });
  firmware = (await a.json()).versionen[0];
  if (!(await fetch(firmware.datei, { method: 'HEAD' })).ok) throw new Error('Datei fehlt');
  $('version').textContent = 'v' + firmware.version;
} catch (e) { log.writeLine('Firmware: ' + e); firmware = null; $('version').hidden = true; }
wechsel('bereit'); sprachen(sprache);
