/* Emulator runtime. The screen state machine, button and LED logic mirror
 * main/main.c; the TF card and the PC receiver are simulated. Drawing uses
 * ui.js, the pixel-exact mirror of main/ui.c. */
(function () {
  'use strict';

  var LONG_PRESS_MS = 1000;
  var DEMO_FILES = 24, DEMO_BYTES = 6 * 1048576, DEMO_MS = 7000;
  var JOB_IDLE = 0, JOB_CHECKING = 1, JOB_RUNNING = 2, JOB_OK = 3, JOB_FAIL = 4;
  var EV_NONE = 0, EV_SHORT = 1, EV_LONG = 2;

  /* Simulated TF card content (a few nods to Maurice Leblanc's stories). */
  var CARD = [
    ['FOTO/LA_COLLANA_DELLA_REGINA.JPG', 1843200],
    ['FOTO/SALA_APOLLO.JPG', 1228800],
    ['PIANI/PIANTINA_LOUVRE.PDF', 942080],
    ['PIANI/ORARI_GUARDIE.XLSX', 184320],
    ['LETTERE/BIGLIETTO_DA_VISITA.PNG', 348160],
    ['LETTERE/PER_GANIMARD.TXT', 2048],
    ['LIBRI/GENTLEMAN_CAMBRIOLEUR.EPUB', 655360],
    ['LIBRI/LA_GUGLIA_CAVA.EPUB', 598016],
    ['AUDIO/TEMA.MP3', 1572864],
    ['NOTE/PIANO_B.TXT', 1337],
    ['NOTE/813.TXT', 813]
  ];
  var CARD_BYTES = CARD.reduce(function (a, f) { return a + f[1]; }, 0);
  var USB_KBS = 1000;

  var $ = function (id) { return document.getElementById(id); };
  var canvas = $('lcd'), ctx = canvas.getContext('2d');
  var img = ctx.createImageData(GFX_W, GFX_H);
  var term = $('term'), filesEl = $('files');

  var sim = { card: 'files', pc: true };
  var btn = { down: false, saw: false, pressed: false, longSent: false, tDown: 0 };
  var screen = SCR_SPLASH, screenT0 = performance.now();
  var phase = JOB_IDLE, model = emptyModel(), job = null;

  function emptyModel() {
    return { progress_pm: 0, files_done: 0, files_total: 0, mb10_done: 0, mb10_total: 0,
             speed_kbs: 0, demo: 0, error: 0, name: '' };
  }

  /* ---------- PC terminal (same messages as tools/receiver.py) ---------- */
  var live = null;
  function say(text, cls) {
    var line = document.createElement('div');
    if (cls) line.className = cls;
    line.textContent = text;
    term.appendChild(line);
    while (term.childNodes.length > 200) term.removeChild(term.firstChild);
    term.scrollTop = term.scrollHeight;
    return line;
  }
  function mb(n) { return (n / 1048576).toFixed(1); }
  function stamp() {
    var d = new Date(), p = function (n) { return String(n).padStart(2, '0'); };
    return d.getFullYear() + p(d.getMonth() + 1) + p(d.getDate()) + '-' + p(d.getHours()) + p(d.getMinutes()) + p(d.getSeconds());
  }
  function pcBanner() {
    say('$ python tools/receiver.py', 'cmd');
    say('Lupin Dongle receiver. Ctrl+C per uscire.');
    say('Connesso a COM7. Premi BOOT sul dongle.');
  }

  /* ---------- TF card list ---------- */
  function renderCard() {
    filesEl.replaceChildren();
    var rows = sim.card === 'files' ? CARD : [];
    rows.forEach(function (f, i) {
      var li = document.createElement('li');
      li.id = 'f' + i;
      var n = document.createElement('span');
      n.className = 'fname';
      n.textContent = f[0];
      var s = document.createElement('span');
      s.className = 'fsize';
      s.textContent = f[1] >= 1048576 ? mb(f[1]) + ' MB' : Math.max(1, Math.round(f[1] / 1024)) + ' KB';
      li.appendChild(n);
      li.appendChild(s);
      filesEl.appendChild(li);
    });
    $('cardTotal').textContent = sim.card === 'files' ? CARD.length + ' file, ' + mb(CARD_BYTES) + ' MB'
      : sim.card === 'empty' ? 'Scheda inserita ma senza file.' : 'Nessuna scheda nello slot.';
    $('dongle').classList.toggle('no-card', sim.card === 'none');
  }
  function markFiles(done, current) {
    for (var i = 0; i < CARD.length; i++) {
      var li = $('f' + i);
      if (!li) return;
      li.className = i < done ? 'sent' : (i === current ? 'current' : '');
    }
  }

  /* ---------- simulated job, mirrors job_task() / xfer_run() ---------- */
  function publish(p) {
    model.files_done = p.files_done;
    model.files_total = p.files_total;
    model.progress_pm = p.bytes_total ? Math.floor(p.bytes_done * 1000 / p.bytes_total) : 1000;
    model.mb10_done = Math.floor(p.bytes_done * 10 / 1048576);
    model.mb10_total = Math.floor(p.bytes_total * 10 / 1048576);
    model.speed_kbs = p.speed_kbs;
    model.name = p.name.length > 47 ? p.name.slice(p.name.length - 47) : p.name;
    phase = JOB_RUNNING;
  }
  function finish(err) {
    model.error = err;
    phase = err === UI_ERR_NONE ? JOB_OK : JOB_FAIL;
    job = null;
  }
  function startJob(demo) {
    model = emptyModel();
    model.demo = demo ? 1 : 0;
    phase = JOB_CHECKING;
    var t0 = performance.now();
    job = { demo: demo, t0: t0, last: t0, bytes: 0, file: 0, inFile: 0, speedT0: t0, speedB0: 0,
            speed: 0, stall: 0, step: demo ? demoStep : transferStep, started: false };
  }
  function demoStep(now) {
    var el = Math.min(Math.floor(now - job.t0), DEMO_MS);
    var done = Math.floor(DEMO_BYTES * el / DEMO_MS);
    var files = Math.floor(done * DEMO_FILES / DEMO_BYTES);
    var n = files < DEMO_FILES ? files + 1 : DEMO_FILES;
    publish({ files_done: files, files_total: DEMO_FILES, bytes_done: done, bytes_total: DEMO_BYTES,
              speed_kbs: Math.floor(DEMO_BYTES / 1024 * 1000 / DEMO_MS),
              name: 'DEMO/COLPO_' + String(n).padStart(2, '0') + '.DAT' });
    if (el >= DEMO_MS) finish(UI_ERR_NONE);
  }
  function transferStep(now) {
    var el = now - job.t0;
    if (!job.started) {
      /* The firmware tries a 4-bit then a 1-bit mount before giving up. */
      if (sim.card === 'none') { if (el > 900) finish(UI_ERR_NO_CARD); return; }
      if (sim.card === 'empty') { if (el > 300) finish(UI_ERR_EMPTY); return; }
      if (!sim.pc) { if (el > 2100) finish(UI_ERR_NO_PC); return; }
      if (el < 80) return;
      job.started = true;
      job.last = job.speedT0 = now;
      job.session = 'ricevuti\\' + stamp();
      say('Dongle collegato, attendo i file...');
      say('Ricevo ' + CARD.length + ' file (' + mb(CARD_BYTES) + ' MB) in ' + job.session);
      live = say('', 'live');
      job.wall = now;
    }
    if (sim.card === 'none') {
      say('Trasferimento interrotto: il dongle non risponde.', 'err');
      live = null;
      return finish(UI_ERR_IO);
    }
    if (!sim.pc) {
      job.stall += now - job.last;
      job.last = now;
      if (job.stall >= 3000) finish(UI_ERR_IO);
      return;
    }
    var dt = now - job.last;
    job.last = now;
    var jitter = 0.92 + 0.16 * Math.abs(Math.sin(now / 371));
    var budget = Math.floor(USB_KBS * 1024 * jitter * dt / 1000);
    while (budget > 0 && job.file < CARD.length) {
      var left = CARD[job.file][1] - job.inFile, n = Math.min(left, budget);
      job.inFile += n; job.bytes += n; budget -= n;
      if (job.inFile >= CARD[job.file][1]) { job.file++; job.inFile = 0; }
    }
    if (now - job.speedT0 >= 500) {
      job.speed = Math.floor((job.bytes - job.speedB0) * 1000 / (now - job.speedT0) / 1024);
      job.speedT0 = now;
      job.speedB0 = job.bytes;
    }
    var cur = Math.min(job.file, CARD.length - 1);
    publish({ files_done: job.file, files_total: CARD.length, bytes_done: job.bytes,
              bytes_total: CARD_BYTES, speed_kbs: job.speed, name: CARD[cur][0] });
    markFiles(job.file, job.file);
    var pct = Math.floor(job.bytes * 100 / CARD_BYTES), bars = Math.floor(pct / 5);
    if (live) live.textContent = '[' + '#'.repeat(bars) + '.'.repeat(20 - bars) + '] ' +
      String(pct).padStart(3, ' ') + '%  ' + job.file + '/' + CARD.length + '  ' +
      mb(job.bytes) + '/' + mb(CARD_BYTES) + ' MB  ' + CARD[cur][0];
    if (job.file >= CARD.length) {
      var secs = Math.max((now - job.wall) / 1000, 0.001);
      say('COMPLETE: ' + CARD.length + '/' + CARD.length + ' file, ' + mb(CARD_BYTES) + ' MB in ' +
          secs.toFixed(1) + ' s (' + Math.round(CARD_BYTES / 1024 / secs) + ' KB/s)', 'ok');
      say('Pronto per un altro trasferimento. Premi BOOT sul dongle.');
      live = null;
      finish(UI_ERR_NONE);
    }
  }

  /* ---------- button, mirrors poll_button() ---------- */
  /* btn.saw latches taps shorter than one animation frame (mouse clicks);
   * a physical BOOT press always lasts longer than the firmware's 33 ms poll. */
  function pollButton(now, scr) {
    var down = btn.down || btn.saw;
    btn.saw = false;
    if (down && !btn.pressed) {
      btn.pressed = true; btn.longSent = false; btn.tDown = now; btn.screen = scr;
    } else if (down && !btn.longSent && now - btn.tDown >= LONG_PRESS_MS) {
      btn.longSent = true;
      return btn.screen === scr ? EV_LONG : EV_NONE;
    } else if (!down && btn.pressed) {
      btn.pressed = false;
      if (!btn.longSent && btn.screen === scr) return EV_SHORT;
    }
    return EV_NONE;
  }
  function press(v) {
    btn.down = v;
    if (v) btn.saw = true;
    $('dongle').classList.toggle('pressing', v);
  }
  ['bootHw', 'bootBig'].forEach(function (id) {
    var el = $(id);
    el.addEventListener('pointerdown', function (e) {
      e.preventDefault();
      press(true);
      try { el.setPointerCapture(e.pointerId); } catch (err) { /* synthetic pointer */ }
    });
    el.addEventListener('pointerup', function () { press(false); });
    el.addEventListener('pointercancel', function () { press(false); });
    el.addEventListener('keydown', function (e) {
      if ((e.key === ' ' || e.key === 'Enter') && !e.repeat) { e.preventDefault(); press(true); }
    });
    el.addEventListener('keyup', function (e) {
      if (e.key === ' ' || e.key === 'Enter') { e.preventDefault(); press(false); }
    });
  });

  /* ---------- LED, mirrors update_led() ---------- */
  function updateLed(scr, t) {
    var r = 0, g = 0, b = 0;
    if (scr === SCR_SPLASH || scr === SCR_IDLE) {
      var ph = t % 3000, k = ph < 1500 ? ph : 3000 - ph, v = 20 + Math.floor(k * 140 / 1500);
      r = v; g = Math.floor(v * 2 / 3);
    } else if (scr === SCR_OPEN || scr === SCR_LOADING) { g = 180; b = 40; }
    else if (scr === SCR_DONE) { g = 60; b = 255; }
    else { r = Math.floor(t / 300) % 2 ? 0 : 200; }
    var m = Math.max(r, g, b, 1), s = 255 / m;
    var led = $('led');
    led.style.setProperty('--led', 'rgb(' + Math.round(r * s) + ',' + Math.round(g * s) + ',' + Math.round(b * s) + ')');
    led.style.setProperty('--glow', (m / 255).toFixed(2));
  }

  var LABELS = ['Avvio', 'Pronto', 'Connessione', 'Caricamento', 'Complete', 'Errore'];
  function updateStatus(scr) {
    var txt = LABELS[scr];
    if (scr === SCR_LOADING) txt += ' ' + Math.floor(model.progress_pm / 10) + '%';
    $('stateText').textContent = txt;
    $('state').dataset.s = String(scr);
  }

  function blit() {
    var d = img.data;
    for (var i = 0; i < GFX_W * GFX_H; i++) {
      var v = gfx_fb[i];
      d[i * 4] = ((v >> 11) * 527 + 23) >> 6;
      d[i * 4 + 1] = (((v >> 5) & 63) * 259 + 33) >> 6;
      d[i * 4 + 2] = ((v & 31) * 527 + 23) >> 6;
      d[i * 4 + 3] = 255;
    }
    ctx.putImageData(img, 0, 0);
  }

  /* ---------- main loop, mirrors app_main() ---------- */
  function frame() {
    var now = performance.now();
    var ev = pollButton(now, screen);
    if (job) job.step(now);
    var t = Math.floor(now - screenT0), next = screen;
    switch (screen) {
      case SCR_SPLASH: if (t >= UI_SPLASH_MS || ev !== EV_NONE) next = SCR_IDLE; break;
      case SCR_IDLE:
        if (ev !== EV_NONE) {
          startJob(ev === EV_LONG);
          if (sim.card === 'files') markFiles(0, -1);
          next = SCR_OPEN;
        }
        break;
      case SCR_OPEN:
        if (t >= UI_OPEN_MS) {
          if (phase === JOB_FAIL) next = SCR_ERROR;
          else if (phase === JOB_RUNNING) next = SCR_LOADING;
          else if (phase === JOB_OK) next = SCR_DONE;
        }
        break;
      case SCR_LOADING:
        if (phase === JOB_OK) next = SCR_DONE;
        else if (phase === JOB_FAIL) next = SCR_ERROR;
        break;
      default: if (ev !== EV_NONE) next = SCR_IDLE; break;
    }
    if (next !== screen) { screen = next; screenT0 = now; t = 0; }
    ui_render(screen, t, model);
    blit();
    updateLed(screen, t);
    updateStatus(screen);
    requestAnimationFrame(frame);
  }

  /* ---------- controls ---------- */
  Array.prototype.forEach.call(document.querySelectorAll('input[name="card"]'), function (r) {
    r.addEventListener('change', function () { if (r.checked) { sim.card = r.value; renderCard(); } });
  });
  $('pcOn').addEventListener('change', function (e) {
    sim.pc = e.target.checked;
    if (sim.pc) pcBanner(); else { say('^C', 'cmd'); say('Uscita.'); live = null; }
  });
  $('replug').addEventListener('click', function () {
    job = null; phase = JOB_IDLE; model = emptyModel(); live = null;
    screen = SCR_SPLASH; screenT0 = performance.now();
    markFiles(0, -1);
    if (sim.pc) {
      say('Connessione persa (dispositivo scollegato). Riprovo...', 'err');
      say('Connesso a COM7. Premi BOOT sul dongle.');
    }
  });

  renderCard();
  pcBanner();
  requestAnimationFrame(frame);
})();
