/* Sampler – record, trim, export. No build step, no dependencies besides vendor/lame.min.js. */
'use strict';

const $ = (id) => document.getElementById(id);
const clamp = (v, a, b) => Math.min(b, Math.max(a, v));

/* ---------- formatting ---------- */
function fmt(t, decimals = 2) {
  t = Math.max(0, t || 0);
  const m = Math.floor(t / 60);
  const s = t - m * 60;
  return `${m}:${s.toFixed(decimals).padStart(decimals ? 3 + decimals : 2, '0')}`;
}
function stamp() {
  const d = new Date(), p = (n) => String(n).padStart(2, '0');
  return `${p(d.getMonth() + 1)}-${p(d.getDate())} ${p(d.getHours())}.${p(d.getMinutes())}`;
}
function safeName(n) { return (n || 'sample').replace(/[\\/:*?"<>|]+/g, '-').trim() || 'sample'; }

/* ---------- notices ---------- */
let noticeTimer;
function notify(msg, { error = false, sticky = false } = {}) {
  const el = $('notice');
  el.textContent = msg;
  el.className = 'notice' + (error ? ' err' : '');
  el.hidden = false;
  clearTimeout(noticeTimer);
  if (!sticky) noticeTimer = setTimeout(() => (el.hidden = true), 9000);
}
function clearNotice() { $('notice').hidden = true; }

/* ---------- busy overlay (progress while importing / processing) ---------- */
const APP_VERSION = '4';
const busy = {
  show(title) { $('busy-title').textContent = title; this.set('', null); $('busy').hidden = false; },
  /* frac: 0..1 for a real bar, null for an animated "working" bar */
  set(detail, frac) {
    $('busy-detail').textContent = detail;
    const bar = $('busy-bar'), fill = $('busy-fill');
    bar.classList.toggle('indet', frac == null);
    fill.style.width = frac == null ? '' : Math.round(clamp(frac, 0, 1) * 100) + '%';
  },
  hide() { $('busy').hidden = true; },
};
/* If iOS kills the tab mid-import we can't catch it, so leave a breadcrumb and report it next launch. */
function stage(s) { try { s ? localStorage.setItem('sampler.stage', JSON.stringify({ s, t: Date.now(), v: APP_VERSION })) : localStorage.removeItem('sampler.stage'); } catch (_) {} }
function reportCrash() {
  try {
    const o = JSON.parse(localStorage.getItem('sampler.stage') || 'null');
    if (o) { localStorage.removeItem('sampler.stage'); notify(`The app was closed by iOS during: ${o.s}. That usually means the clip was too big for the phone’s memory. Try a shorter part of it.`, { error: true, sticky: true }); }
  } catch (_) {}
}

/* ---------- audio context & session ---------- */
let ctx;
function getCtx() {
  if (!ctx) ctx = new (window.AudioContext || window.webkitAudioContext)();
  if (ctx.state === 'suspended') ctx.resume().catch(() => {});
  return ctx;
}
/* iOS 16.4+: 'play-and-record' keeps the mic usable alongside other audio;
   'playback' routes to the loud speaker (play-and-record defaults to the earpiece). */
function setAudioSession(type) {
  try { if (navigator.audioSession) navigator.audioSession.type = type; } catch (_) {}
}

/* ---------- IndexedDB library ---------- */
const DB = 'sampler', STORE = 'recordings';
function db() {
  return new Promise((res, rej) => {
    const r = indexedDB.open(DB, 1);
    r.onupgradeneeded = () => r.result.createObjectStore(STORE, { keyPath: 'id' });
    r.onsuccess = () => res(r.result);
    r.onerror = () => rej(r.error);
  });
}
async function tx(mode, fn) {
  const d = await db();
  return new Promise((res, rej) => {
    const t = d.transaction(STORE, mode);
    const out = fn(t.objectStore(STORE));
    t.oncomplete = () => res(out && out.result !== undefined ? out.result : undefined);
    t.onerror = () => rej(t.error);
  });
}
const dbAll = () => tx('readonly', (s) => s.getAll());
const dbPut = (rec) => tx('readwrite', (s) => s.put(rec));
const dbDel = (id) => tx('readwrite', (s) => s.delete(id));

/* ---------- library UI ---------- */
async function renderLibrary() {
  let items = [];
  try { items = await dbAll(); } catch (_) { notify('Storage is unavailable (private browsing?). Recordings will not be saved.', { error: true }); }
  items.sort((a, b) => b.created - a.created);
  const ul = $('library');
  ul.innerHTML = '';
  $('library-empty').hidden = items.length > 0;
  for (const it of items) {
    const li = document.createElement('li');
    const meta = document.createElement('div');
    meta.className = 'meta';
    const nm = document.createElement('div'); nm.className = 'nm'; nm.textContent = it.name;
    const sub = document.createElement('div'); sub.className = 'hint';
    sub.textContent = `${fmt(it.duration, 1)} · ${new Date(it.created).toLocaleString([], { dateStyle: 'medium', timeStyle: 'short' })}`;
    meta.append(nm, sub);
    meta.onclick = () => openEditor(it);
    const del = document.createElement('button');
    del.className = 'del'; del.textContent = '🗑'; del.setAttribute('aria-label', 'Delete ' + it.name);
    del.onclick = async () => {
      if (!confirm(`Delete "${it.name}"?`)) return;
      await dbDel(it.id); renderLibrary();
    };
    li.append(meta, del);
    ul.append(li);
  }
}

/* =====================================================================
   RECORDING
   ===================================================================== */
const rec = { stream: null, mr: null, chunks: [], t0: 0, raf: 0, analyser: null, src: null,
              wake: null, keep: null, mutedAt: 0, mutedTotal: 0, on: false, mime: '' };

function pickMime() {
  const c = ['audio/mp4', 'audio/webm;codecs=opus', 'audio/webm', 'audio/ogg;codecs=opus'];
  return c.find((m) => window.MediaRecorder && MediaRecorder.isTypeSupported(m)) || '';
}

/* A 1-second silent WAV, looped, keeps iOS treating the page as "playing audio". */
function silentWavUrl() {
  const sr = 8000, n = sr, buf = new ArrayBuffer(44 + n * 2), v = new DataView(buf);
  const w = (o, s) => [...s].forEach((c, i) => v.setUint8(o + i, c.charCodeAt(0)));
  w(0, 'RIFF'); v.setUint32(4, 36 + n * 2, true); w(8, 'WAVEfmt '); v.setUint32(16, 16, true);
  v.setUint16(20, 1, true); v.setUint16(22, 1, true); v.setUint32(24, sr, true); v.setUint32(28, sr * 2, true);
  v.setUint16(32, 2, true); v.setUint16(34, 16, true); w(36, 'data'); v.setUint32(40, n * 2, true);
  return URL.createObjectURL(new Blob([buf], { type: 'audio/wav' }));
}

async function startRecording() {
  clearNotice();
  if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia || !window.MediaRecorder) {
    return notify('This browser can’t record audio. On iPhone use Safari on iOS 14.3 or later.', { error: true });
  }
  if (!window.isSecureContext) {
    return notify('Recording needs HTTPS. Open the hosted (https://) version of this app.', { error: true });
  }
  const raw = $('opt-raw').checked, alive = $('opt-alive').checked;
  getCtx(); // create inside the tap so iOS allows audio
  setAudioSession('play-and-record');

  // Start the keep-alive element synchronously inside the tap gesture.
  if (alive) {
    rec.keep = new Audio(silentWavUrl());
    rec.keep.loop = true; rec.keep.volume = 0.01; rec.keep.setAttribute('playsinline', '');
    rec.keep.play().catch(() => {});
  }

  try {
    rec.stream = await navigator.mediaDevices.getUserMedia({
      audio: raw
        ? { echoCancellation: false, noiseSuppression: false, autoGainControl: false, channelCount: { ideal: 2 } }
        : true,
    });
  } catch (e) {
    stopKeepAlive();
    const denied = e && (e.name === 'NotAllowedError' || e.name === 'SecurityError');
    return notify(denied
      ? 'Microphone permission was denied. Allow it in Settings › Safari › Microphone (or the site prompt) and try again.'
      : 'Couldn’t open the microphone: ' + (e && e.message), { error: true });
  }

  rec.mime = pickMime();
  rec.chunks = [];
  rec.mutedTotal = 0; rec.mutedAt = 0;
  rec.mr = new MediaRecorder(rec.stream, rec.mime ? { mimeType: rec.mime } : undefined);
  rec.mr.ondataavailable = (e) => { if (e.data && e.data.size) rec.chunks.push(e.data); };
  rec.mr.onstop = finishRecording;
  rec.mr.onerror = (e) => notify('Recording error: ' + (e.error && e.error.message), { error: true });

  const track = rec.stream.getAudioTracks()[0];
  track.onmute = () => { rec.mutedAt = performance.now(); notify('iOS paused the microphone (app in background or interrupted). Recording resumes when it comes back.', { sticky: true }); };
  track.onunmute = () => {
    if (rec.mutedAt) {
      const s = (performance.now() - rec.mutedAt) / 1000; rec.mutedTotal += s; rec.mutedAt = 0;
      notify(`Mic was interrupted for ${s.toFixed(1)} s. That part may be silent.`);
    }
  };
  track.onended = () => { if (rec.on) { notify('The microphone was stopped by the system. Saved what was captured.', { error: true }); stopRecording(); } };

  // level meter
  const c = getCtx();
  rec.src = c.createMediaStreamSource(rec.stream);
  rec.analyser = c.createAnalyser(); rec.analyser.fftSize = 1024;
  rec.src.connect(rec.analyser);

  rec.mr.start(1000);
  rec.t0 = performance.now(); rec.on = true;
  $('rec-btn').classList.add('on'); $('rec-btn').setAttribute('aria-label', 'Stop recording');
  $('rec-status').textContent = 'Recording… switch to your music app now';
  requestWake();
  setMediaSession(true);
  tickRecording();
}

let peakHold = 0;
function tickRecording() {
  if (!rec.on) return;
  const el = (performance.now() - rec.t0) / 1000;
  $('timer').textContent = fmt(el, 1);
  const a = rec.analyser, data = new Float32Array(a.fftSize);
  a.getFloatTimeDomainData(data);
  let pk = 0; for (let i = 0; i < data.length; i++) pk = Math.max(pk, Math.abs(data[i]));
  const lvl = clamp(Math.pow(pk, 0.5), 0, 1);
  peakHold = Math.max(lvl, peakHold - 0.01);
  $('meter-fill').style.width = lvl * 100 + '%';
  $('meter-peak').style.left = `calc(${peakHold * 100}% - 2px)`;
  rec.raf = requestAnimationFrame(tickRecording);
}

function stopRecording() {
  if (!rec.on) return;
  rec.on = false;
  cancelAnimationFrame(rec.raf);
  rec.elapsed = (performance.now() - rec.t0) / 1000;
  try { rec.mr.stop(); } catch (_) {}
  rec.stream.getTracks().forEach((t) => t.stop());
  try { rec.src.disconnect(); } catch (_) {}
  stopKeepAlive(); releaseWake(); setMediaSession(false);
  $('rec-btn').classList.remove('on'); $('rec-btn').setAttribute('aria-label', 'Start recording');
  $('rec-btn').disabled = true;
  $('rec-status').textContent = 'Processing…';
  $('meter-fill').style.width = '0%';
}

async function finishRecording() {
  busy.show('Processing recording');
  try {
    const type = rec.mr.mimeType || rec.mime || 'audio/mp4';
    const blob = new Blob(rec.chunks, { type });
    if (!blob.size) throw new Error('No audio was captured.');
    const item = await saveBlob(blob, `Recording ${stamp()}`, { duration: rec.elapsed });
    $('timer').textContent = '0:00.0';
    $('rec-status').textContent = 'Tap to record';
    $('rec-btn').disabled = false;
    busy.hide();
    await renderLibrary();
    openEditor(item);
  } catch (e) {
    busy.hide(); stage(null);
    $('rec-btn').disabled = false; $('rec-status').textContent = 'Tap to record';
    notify('Couldn’t process the recording: ' + e.message, { error: true });
  }
}

async function saveBlob(blob, name, hint = {}) {
  const buf = await decode(blob, hint);
  const item = { id: Date.now() + '-' + Math.random().toString(36).slice(2, 7), name, created: Date.now(),
                 blob, duration: buf.duration, channels: hint.channels || buf.numberOfChannels, rate: hint.rate || 0,
                 src: hint.src || '', offset: hint.offset || 0 };
  try { await dbPut(item); } catch (_) { notify('Couldn’t save to device storage; editing this session only.', { error: true }); }
  item._buf = buf;
  return item;
}

/* ---------- memory-safe decoding ----------
   Decoded audio is Float32 PCM: 44.1 kHz stereo is ~21 MB per minute. iOS kills a tab that
   uses too much memory, so we cap decoded size by picking a lower sample rate for long clips. */
const PCM_BUDGET = 150e6; // bytes
const MIN_RATE = 16000;   // never go below this (8 kHz bandwidth is fine for speech)
const maxSecsFor = (ch) => PCM_BUDGET / (MIN_RATE * ch * 4);
function pickRate(seconds, channels, nativeRate) {
  for (const r of [48000, 44100, 32000, 22050, MIN_RATE]) {
    if (r <= nativeRate && seconds * r * channels * 4 <= PCM_BUDGET) return r;
  }
  return MIN_RATE;
}
function probeDuration(blob) {
  return new Promise((resolve) => {
    const a = new Audio(), u = URL.createObjectURL(blob);
    const done = (d) => { URL.revokeObjectURL(u); a.removeAttribute('src'); resolve(d); };
    a.preload = 'metadata';
    a.onloadedmetadata = () => done(isFinite(a.duration) ? a.duration : 0);
    a.onerror = () => done(0);
    setTimeout(() => done(0), 4000);
    a.src = u;
  });
}
async function decode(blob, hint = {}, forceRate = 0, quiet = false) {
  let secs = hint.duration || (await probeDuration(blob)) || (blob.size * 8) / 128000; // last resort: assume 128 kbps
  const ch = hint.channels || 2, rate = forceRate || pickRate(secs, ch, hint.rate || 48000);
  if (secs > maxSecsFor(ch) * 1.02) {
    throw new Error(`this audio is ${Math.round(secs / 60)} min long; the editor can open about ${Math.floor(maxSecsFor(ch) / 60)} min at a time`);
  }
  if (blob.size > 250e6) throw new Error('That file is too large to process on this device.');
  stage(`decoding ${Math.round(secs / 60)} min of audio at ${rate} Hz`);
  if (!quiet) busy.set(`Decoding ${Math.round(secs / 60) || '<1'} min of audio… keep this screen open`, null);
  const ab = await blob.arrayBuffer();
  const OAC = window.OfflineAudioContext || window.webkitOfflineAudioContext;
  const oc = new OAC(2, 1, rate); // decodeAudioData resamples to this context's rate
  const out = await new Promise((res, rej) => {
    const p = oc.decodeAudioData(ab, res, rej); // callback form works on every Safari
    if (p && p.catch) p.catch(rej);
  });
  stage(null);
  return out;
}

/* ---------- pull the AAC track out of an MP4/MOV without loading the video ----------
   Reads only the file's index (moov) and the audio sample bytes using Blob.slice, then wraps each
   AAC frame in a 7-byte ADTS header. Result is a tiny audio-only blob (~1 MB per minute). */
const str4 = (dv, o) => String.fromCharCode(dv.getUint8(o), dv.getUint8(o + 1), dv.getUint8(o + 2), dv.getUint8(o + 3));
const u64 = (dv, o) => dv.getUint32(o) * 4294967296 + dv.getUint32(o + 4);
function* boxes(dv, start, end) {
  let p = start;
  while (p + 8 <= end) {
    let size = dv.getUint32(p), hdr = 8;
    const type = str4(dv, p + 4);
    if (size === 1) { size = u64(dv, p + 8); hdr = 16; } else if (size === 0) size = end - p;
    if (size < hdr || p + size > end) break;
    yield { type, s: p + hdr, e: p + size, start: p };
    p += size;
  }
}
const child = (dv, box, type) => { if (!box) return null; for (const b of boxes(dv, box.s, box.e)) if (b.type === type) return b; return null; };
function findDeep(dv, box, type) {
  for (const b of boxes(dv, box.s, box.e)) { if (b.type === type) return b; if (b.type === 'wave') { const r = findDeep(dv, b, type); if (r) return r; } }
  return null;
}
async function topBox(file, want) {
  let off = 0;
  while (off + 8 <= file.size) {
    const dv = new DataView(await file.slice(off, off + 16).arrayBuffer());
    let size = dv.getUint32(0), hdr = 8;
    const type = str4(dv, 4);
    if (size === 1) { size = u64(dv, 8); hdr = 16; } else if (size === 0) size = file.size - off;
    if (type === want) return { off: off + hdr, size: size - hdr };
    if (size < 8) return null;
    off += size;
  }
  return null;
}
const PAD = 1.5; // seconds of overlap kept at each cut
const AAC_RATES = [96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350];

/* onProgress(frac, text); pickRange(info) may return {from, len} in seconds (or null to cancel). */
async function extractAac(file, onProgress = () => {}, pickRange = async () => ({})) {
  onProgress(0, 'Reading file index…');
  const m = await topBox(file, 'moov');
  if (!m || m.size > 96e6) return null;
  const dv = new DataView(await file.slice(m.off, m.off + m.size).arrayBuffer());
  for (const trak of boxes(dv, 0, dv.byteLength)) {
    if (trak.type !== 'trak') continue;
    const mdia = child(dv, trak, 'mdia'), hdlr = child(dv, mdia, 'hdlr');
    if (!hdlr || str4(dv, hdlr.s + 8) !== 'soun') continue;
    const stbl = child(dv, child(dv, mdia, 'minf'), 'stbl'), stsd = child(dv, stbl, 'stsd');
    if (!stsd) return null;
    const e0 = stsd.s + 8; // first sample entry
    if (str4(dv, e0 + 4) !== 'mp4a') return null; // not AAC (e.g. ALAC/PCM): caller falls back
    const ver = dv.getUint16(e0 + 16), entry = { s: e0 + 8 + 28 + (ver === 1 ? 16 : 0), e: e0 + dv.getUint32(e0) };
    if (ver > 1) return null;
    const esds = findDeep(dv, entry, 'esds'); if (!esds) return null;
    // esds -> ES_Descr(3) -> DecoderConfig(4) -> DecSpecificInfo(5) = AudioSpecificConfig
    let p = esds.s + 4;
    const len = () => { let n = 0, b; do { b = dv.getUint8(p++); n = (n << 7) | (b & 0x7f); } while (b & 0x80); return n; };
    if (dv.getUint8(p++) !== 3) return null; len(); p += 2; const fl = dv.getUint8(p++);
    if (fl & 0x80) p += 2; if (fl & 0x40) p += 1 + dv.getUint8(p); if (fl & 0x20) p += 2;
    if (dv.getUint8(p++) !== 4) return null; len(); p += 13;
    if (dv.getUint8(p++) !== 5) return null; len();
    const b0 = dv.getUint8(p), b1 = dv.getUint8(p + 1);
    const objType = b0 >> 3, fIdx = ((b0 & 7) << 1) | (b1 >> 7), chan = (b1 >> 3) & 15;
    if (objType < 1 || objType > 4 || fIdx > 12 || chan < 1 || chan > 6) return null; // AAC LC/Main/SSR/LTP only
    const rate = AAC_RATES[fIdx], channels = chan > 2 ? 2 : chan;

    const stsz = child(dv, stbl, 'stsz'), stsc = child(dv, stbl, 'stsc');
    const stco = child(dv, stbl, 'stco'), co64 = child(dv, stbl, 'co64');
    if (!stsz || !stsc || !(stco || co64)) return null;
    const fixed = dv.getUint32(stsz.s + 4), count = dv.getUint32(stsz.s + 8);
    const sizeOf = (i) => (fixed ? fixed : dv.getUint32(stsz.s + 12 + i * 4));
    const runs = []; const nr = dv.getUint32(stsc.s + 4);
    for (let i = 0; i < nr; i++) runs.push({ first: dv.getUint32(stsc.s + 8 + i * 12), per: dv.getUint32(stsc.s + 12 + i * 12) });
    const cbox = stco || co64, nChunks = dv.getUint32(cbox.s + 4);
    const chunkOff = (i) => (stco ? dv.getUint32(cbox.s + 8 + i * 4) : u64(dv, cbox.s + 8 + i * 8));

    // Decide which part to import BEFORE reading any audio, so a huge recording never gets loaded.
    const total = (count * 1024) / rate, maxSecs = Math.floor(maxSecsFor(channels));
    let from = 0, lenSecs = total;
    if (total > maxSecs) {
      const r = await pickRange({ duration: total, channels, rate, maxSecs });
      if (!r) throw new Error('cancelled');
      from = clamp(r.from || 0, 0, Math.max(0, total - maxSecs)); lenSecs = Math.min(maxSecs, total - from); // never start so late that only a sliver is left
    }
    // Pad each cut by PAD seconds so neighbouring pieces overlap; merging then lines them up exactly.
    const endAt = from + lenSecs;
    const fromP = from > 0 ? Math.max(0, from - PAD) : 0, toP = endAt < total - 0.01 ? Math.min(total, endAt + PAD) : total;
    const s0 = Math.floor((fromP * rate) / 1024), s1 = Math.min(count, Math.ceil((toP * rate) / 1024));
    lenSecs = ((s1 - s0) * 1024) / rate;

    const blobs = []; let pend = [], pendBytes = 0, sample = 0, run = 0;
    const flush = () => { if (pend.length) { blobs.push(new Blob(pend)); pend = []; pendBytes = 0; } };
    stage(`extracting audio (${Math.round(lenSecs / 60)} min)`);
    for (let c = 0; c < nChunks && sample < s1; c++) {
      while (run + 1 < runs.length && runs[run + 1].first <= c + 1) run++;
      const per = Math.min(runs[run].per, count - sample);
      if (sample + per <= s0) { sample += per; continue; } // chunk entirely before the range
      // byte span of this chunk's samples that fall inside [s0, s1)
      let skip = 0, take = 0, first = -1;
      for (let i = 0; i < per; i++) {
        const idx = sample + i, sz = sizeOf(idx);
        if (idx < s0) skip += sz; else if (idx < s1) { if (first < 0) first = i; take += sz; }
      }
      const n = Math.min(per, s1 - sample) - Math.max(0, first);
      if (take > 0) {
        const bytes = new Uint8Array(await file.slice(chunkOff(c) + skip, chunkOff(c) + skip + take).arrayBuffer());
        if (bytes.length < take) return null;
        const out = new Uint8Array(take + 7 * n); let o = 0, q = 0;
        for (let i = first; i < first + n; i++) {
          const sz = sizeOf(sample + i), l7 = sz + 7;
          out[o++] = 0xff; out[o++] = 0xf1; out[o++] = ((objType - 1) << 6) | (fIdx << 2) | (chan >> 2);
          out[o++] = ((chan & 3) << 6) | (l7 >> 11); out[o++] = (l7 >> 3) & 0xff; out[o++] = ((l7 & 7) << 5) | 0x1f; out[o++] = 0xfc;
          out.set(bytes.subarray(q, q + sz), o); o += sz; q += sz;
        }
        pend.push(out); pendBytes += out.length;
        if (pendBytes > 4e6) flush(); // keep only a few MB of loose buffers alive
      }
      sample += per;
      if ((c & 31) === 0) onProgress(clamp((sample - s0) / Math.max(1, s1 - s0), 0, 1), `Extracting audio… ${Math.round(clamp((sample - s0) / Math.max(1, s1 - s0), 0, 1) * 100)}%`);
    }
    flush();
    if (!blobs.length) return null;
    onProgress(1, 'Extracting audio… 100%');
    return { blob: new Blob(blobs, { type: 'audio/aac' }), duration: lenSecs, channels, rate, offset: (s0 * 1024) / rate, total };
  }
  return null; // no audio track
}

function stopKeepAlive() {
  if (rec.keep) { rec.keep.pause(); URL.revokeObjectURL(rec.keep.src); rec.keep = null; }
}
async function requestWake() {
  try { if ('wakeLock' in navigator && $('opt-alive').checked) rec.wake = await navigator.wakeLock.request('screen'); } catch (_) {}
}
function releaseWake() { try { rec.wake && rec.wake.release(); } catch (_) {} rec.wake = null; }
function setMediaSession(on) {
  if (!('mediaSession' in navigator)) return;
  try {
    if (on) {
      navigator.mediaSession.metadata = new MediaMetadata({ title: 'Recording…', artist: 'Sampler' });
      navigator.mediaSession.playbackState = 'playing';
      navigator.mediaSession.setActionHandler('pause', stopRecording);
      navigator.mediaSession.setActionHandler('stop', stopRecording);
    } else {
      navigator.mediaSession.playbackState = 'none';
      navigator.mediaSession.setActionHandler('pause', null);
      navigator.mediaSession.setActionHandler('stop', null);
    }
  } catch (_) {}
}
document.addEventListener('visibilitychange', () => {
  if (document.visibilityState === 'visible' && rec.on) { requestWake(); if (rec.keep) rec.keep.play().catch(() => {}); }
});

$('rec-btn').addEventListener('click', () => (rec.on ? stopRecording() : startRecording()));

/* persist option toggles */
for (const id of ['opt-raw', 'opt-alive']) {
  const el = $(id), v = localStorage.getItem(id);
  if (v !== null) el.checked = v === '1';
  el.addEventListener('change', () => localStorage.setItem(id, el.checked ? '1' : '0'));
}

/* import any audio (or video's audio track) */
/* Import one file into the library. Returns the item, or null if the user cancelled. Throws on failure. */
async function importFile(f) {
  busy.show('Importing');
  busy.set(`Preparing ${(f.size / 1048576).toFixed(0)} MB file…`, null);
  stage('reading the file');
  let blob = f, hint = {}, name = f.name.replace(/\.[^.]+$/, '');
  // For MP4/MOV (screen recordings, m4a) keep only the AAC audio: small, and the video never gets loaded.
  try {
    const x = await extractAac(f, (fr, t) => busy.set(t, fr), async (info) => {
      busy.hide();
      const mins = (s) => Math.round(s / 60);
      const ans = prompt(`This recording has ${mins(info.duration)} min of audio. The editor can open about ${mins(info.maxSecs)} min at a time.\n\nStart importing at which minute? (0 to ${Math.max(0, mins(info.duration - info.maxSecs))})`, '0');
      busy.show('Importing');
      if (ans === null) return null;
      return { from: Math.max(0, parseFloat(ans) || 0) * 60 };
    });
    if (x) {
      blob = x.blob;
      hint = { duration: x.duration, channels: x.channels, rate: x.rate, offset: x.offset, src: `${f.name}|${f.size}|${f.lastModified}` };
      if (x.total > x.duration + 3) name += ` (from ${Math.round(x.offset / 60)} min)`;
    }
  } catch (err) { if (err && err.message === 'cancelled') { busy.hide(); stage(null); return null; } /* else fall back to whole-file decode */ }
  const item = await saveBlob(blob, name, hint);
  busy.hide();
  return item;
}
$('import').addEventListener('change', async (e) => {
  const f = e.target.files[0]; e.target.value = '';
  if (!f) return;
  try {
    const item = await importFile(f);
    if (item) { await renderLibrary(); openEditor(item); }
  } catch (err) {
    busy.hide(); stage(null);
    notify('Couldn’t import that file: ' + (err && err.message || 'unsupported format') + '.', { error: true });
  }
});

/* =====================================================================
   EDITOR
   ===================================================================== */
const ed = { item: null, buf: null, start: 0, end: 0, cursor: 0, zoom: 1, loop: false,
             src: null, playing: false, playT0: 0, playFrom: 0, raf: 0, token: 0, url: null };

async function openEditor(item) {
  stopPlayback();
  try {
    if (!item._buf) busy.show('Opening');
    ed.buf = item._buf || (await decode(item.blob, item));
  } catch (err) { busy.hide(); stage(null); return notify('Couldn’t open that recording: ' + (err && err.message || 'decode failed'), { error: true }); }
  busy.hide();
  ed.item = item;
  ed.start = 0; ed.end = ed.buf.duration; ed.cursor = 0; ed.zoom = 1;
  $('name').value = item.name;
  $('total').textContent = 'Total ' + fmt(ed.buf.duration, 1);
  $('result').hidden = true; $('progress').hidden = true;
  showOnly('view-edit');
  setAudioSession('playback');
  layoutWave();
}
function closeEditor() {
  stopPlayback();
  showOnly('view-home');
  setAudioSession('auto');
  renderLibrary();
}
$('back').onclick = closeEditor;
$('name').addEventListener('change', async () => {
  if (!ed.item) return;
  ed.item.name = $('name').value.trim() || ed.item.name;
  const { _buf, ...rest } = ed.item;
  try { await dbPut(rest); } catch (_) {}
});

/* ---- waveform drawing ---- */
function layoutWave() {
  const scroll = $('wave-scroll');
  const w = Math.round((scroll.clientWidth - 56) * ed.zoom); // 56 = gutters that keep edge handles grabbable
  $('wave-inner').style.width = w + 'px';
  $('zoom-label').textContent = ed.zoom + '×';
  drawWave(w);
  updateSelection();
}
function drawWave(cssW) {
  const dpr = Math.min(window.devicePixelRatio || 1, 3);
  const cv = $('wave'), H = 150;
  const pxW = Math.min(Math.round(cssW * dpr), 8192);
  cv.width = pxW; cv.height = Math.round(H * dpr);
  const g = cv.getContext('2d');
  g.clearRect(0, 0, cv.width, cv.height);
  const ch = ed.buf.numberOfChannels, len = ed.buf.length;
  const data = []; for (let c = 0; c < ch; c++) data.push(ed.buf.getChannelData(c));
  const mid = cv.height / 2, per = len / pxW;
  g.fillStyle = '#78aaff';
  for (let x = 0; x < pxW; x++) {
    const a = Math.floor(x * per), b = Math.min(len, Math.max(a + 1, Math.floor((x + 1) * per)));
    const step = Math.max(1, Math.floor((b - a) / 64)); // subsample long spans for speed
    let mx = 0;
    for (let c = 0; c < ch; c++) for (let i = a; i < b; i += step) { const v = Math.abs(data[c][i]); if (v > mx) mx = v; }
    const h = Math.max(1, mx * mid * 0.95);
    g.fillRect(x, mid - h, 1, h * 2);
  }
  g.fillStyle = 'rgba(255,255,255,.12)'; g.fillRect(0, mid, pxW, 1);
}

const pct = (t) => (t / ed.buf.duration) * 100;
function updateSelection() {
  const d = ed.buf.duration;
  $('h-start').style.left = pct(ed.start) + '%';
  $('h-end').style.left = pct(ed.end) + '%';
  $('shade-l').style.width = pct(ed.start) + '%';
  $('shade-r').style.width = 100 - pct(ed.end) + '%';
  $('playhead').style.left = pct(clamp(ed.cursor, 0, d)) + '%';
  $('t-start').textContent = fmt(ed.start);
  $('t-end').textContent = fmt(ed.end);
  $('t-len').textContent = fmt(ed.end - ed.start);
}

/* ---- handle dragging (pointer events work for touch + mouse) ---- */
const MIN_SEL = 0.05;
function timeFromEvent(e) {
  const r = $('wave-inner').getBoundingClientRect();
  return clamp((e.clientX - r.left) / r.width, 0, 1) * ed.buf.duration;
}
function bindHandle(id, which) {
  const el = $(id);
  el.addEventListener('pointerdown', (e) => { el.setPointerCapture(e.pointerId); el.dataset.drag = '1'; e.preventDefault(); });
  el.addEventListener('pointermove', (e) => {
    if (!el.dataset.drag) return;
    const t = timeFromEvent(e);
    if (which === 'start') ed.start = clamp(t, 0, ed.end - MIN_SEL);
    else ed.end = clamp(t, ed.start + MIN_SEL, ed.buf.duration);
    ed.cursor = which === 'start' ? ed.start : ed.end;
    updateSelection();
  });
  const up = () => { delete el.dataset.drag; if (ed.playing) play(); };
  el.addEventListener('pointerup', up); el.addEventListener('pointercancel', up);
}
bindHandle('h-start', 'start'); bindHandle('h-end', 'end');

/* tap waveform to place playhead */
$('wave').addEventListener('click', (e) => {
  ed.cursor = timeFromEvent(e); updateSelection();
  if (ed.playing) play();
});

for (const b of document.querySelectorAll('.nudge button')) {
  b.addEventListener('click', () => {
    const d = parseFloat(b.dataset.d);
    if (b.dataset.n === 'start') ed.start = clamp(ed.start + d, 0, ed.end - MIN_SEL);
    else ed.end = clamp(ed.end + d, ed.start + MIN_SEL, ed.buf.duration);
    updateSelection();
  });
}
$('set-start').onclick = () => { ed.start = clamp(ed.cursor, 0, ed.end - MIN_SEL); updateSelection(); };
$('set-end').onclick = () => { ed.end = clamp(ed.cursor, ed.start + MIN_SEL, ed.buf.duration); updateSelection(); };

const ZOOMS = [1, 2, 4, 8, 16];
function zoomBy(dir) {
  const i = clamp(ZOOMS.indexOf(ed.zoom) + dir, 0, ZOOMS.length - 1);
  const sc = $('wave-scroll'), center = (sc.scrollLeft + sc.clientWidth / 2) / sc.scrollWidth;
  ed.zoom = ZOOMS[i]; layoutWave();
  sc.scrollLeft = center * sc.scrollWidth - sc.clientWidth / 2;
}
$('zoom-in').onclick = () => zoomBy(1);
$('zoom-out').onclick = () => zoomBy(-1);
window.addEventListener('resize', () => { if (!$('view-edit').hidden) layoutWave(); });

/* ---- playback of the selection ---- */
function play() {
  stopPlayback(true);
  const c = getCtx(), token = ++ed.token;
  const src = c.createBufferSource(); src.buffer = ed.buf; src.connect(c.destination);
  const from = ed.cursor >= ed.start && ed.cursor < ed.end - 0.02 ? ed.cursor : ed.start;
  if (ed.loop) { src.loop = true; src.loopStart = ed.start; src.loopEnd = ed.end; src.start(0, from); }
  else src.start(0, from, ed.end - from);
  src.onended = () => { if (token === ed.token && !ed.loop) { stopPlayback(); ed.cursor = ed.start; updateSelection(); } };
  ed.src = src; ed.playing = true; ed.playT0 = c.currentTime; ed.playFrom = from;
  $('play').textContent = '■ Stop';
  const tick = () => {
    if (token !== ed.token) return;
    let t = ed.playFrom + (c.currentTime - ed.playT0);
    if (ed.loop && t > ed.end) t = ed.start + ((t - ed.start) % (ed.end - ed.start));
    ed.cursor = t; $('playhead').style.left = pct(t) + '%';
    const sc = $('wave-scroll'), x = 28 + (t / ed.buf.duration) * $('wave-inner').offsetWidth;
    if (x < sc.scrollLeft || x > sc.scrollLeft + sc.clientWidth - 20) sc.scrollLeft = x - 40;
    ed.raf = requestAnimationFrame(tick);
  };
  tick();
}
function stopPlayback(keepToken) {
  if (!keepToken) ed.token++;
  cancelAnimationFrame(ed.raf);
  if (ed.src) { try { ed.src.onended = null; ed.src.stop(); } catch (_) {} ed.src = null; }
  ed.playing = false; $('play').textContent = '▶ Play selection';
}
$('play').onclick = () => (ed.playing ? stopPlayback() : play());
$('loop').onclick = () => {
  ed.loop = !ed.loop; $('loop').setAttribute('aria-pressed', ed.loop);
  if (ed.playing) play();
};

/* =====================================================================
   EXPORT
   ===================================================================== */
$('fmt').addEventListener('change', () => { $('br-wrap').hidden = $('fmt').value !== 'mp3'; });

/* Slice the selection into Int16 channel arrays (max 2 channels). */
function renderSelection() {
  const sr = ed.buf.sampleRate;
  const a = Math.floor(ed.start * sr), b = Math.min(ed.buf.length, Math.ceil(ed.end * sr));
  const n = b - a, chs = Math.min(2, ed.buf.numberOfChannels);
  let f = []; for (let c = 0; c < chs; c++) f.push(ed.buf.getChannelData(c).slice(a, b));
  let outCh = chs;
  if ($('opt-mono').checked && chs === 2) { // average L+R into one channel: half the size
    const m = new Float32Array(n); for (let i = 0; i < n; i++) m[i] = (f[0][i] + f[1][i]) / 2;
    f = [m]; outCh = 1;
  }
  if ($('opt-norm').checked) {
    let pk = 0; for (const ch of f) for (let i = 0; i < n; i++) { const v = Math.abs(ch[i]); if (v > pk) pk = v; }
    if (pk > 0.0001) { const g = 0.97 / pk; for (const ch of f) for (let i = 0; i < n; i++) ch[i] *= g; }
  }
  if ($('opt-fade').checked) {
    const fl = Math.min(Math.floor(sr * 0.005), Math.floor(n / 2));
    for (const ch of f) for (let i = 0; i < fl; i++) { const g = i / fl; ch[i] *= g; ch[n - 1 - i] *= g; }
  }
  const out = f.map((ch) => {
    const o = new Int16Array(n);
    for (let i = 0; i < n; i++) { const s = clamp(ch[i], -1, 1); o[i] = s < 0 ? s * 0x8000 : s * 0x7fff; }
    return o;
  });
  return { pcm: out, sr, n, chs: outCh };
}

function encodeWav({ pcm, sr, n, chs }) {
  const bytes = n * chs * 2, buf = new ArrayBuffer(44 + bytes), v = new DataView(buf);
  const w = (o, s) => [...s].forEach((c, i) => v.setUint8(o + i, c.charCodeAt(0)));
  w(0, 'RIFF'); v.setUint32(4, 36 + bytes, true); w(8, 'WAVEfmt '); v.setUint32(16, 16, true);
  v.setUint16(20, 1, true); v.setUint16(22, chs, true); v.setUint32(24, sr, true);
  v.setUint32(28, sr * chs * 2, true); v.setUint16(32, chs * 2, true); v.setUint16(34, 16, true);
  w(36, 'data'); v.setUint32(40, bytes, true);
  let o = 44;
  for (let i = 0; i < n; i++) for (let c = 0; c < chs; c++) { v.setInt16(o, pcm[c][i], true); o += 2; }
  return new Blob([buf], { type: 'audio/wav' });
}

async function encodeMp3({ pcm, sr, n, chs }, kbps, onProgress) {
  if (!window.lamejs) throw new Error('MP3 encoder failed to load.');
  const enc = new lamejs.Mp3Encoder(chs, sr, kbps), parts = [], BLOCK = 1152 * 8;
  let lastYield = performance.now();
  for (let i = 0; i < n; i += BLOCK) {
    const l = pcm[0].subarray(i, i + BLOCK);
    const out = chs === 2 ? enc.encodeBuffer(l, pcm[1].subarray(i, i + BLOCK)) : enc.encodeBuffer(l);
    if (out.length) parts.push(out);
    if (performance.now() - lastYield > 30) { // keep the UI responsive
      onProgress(i / n); await new Promise((r) => setTimeout(r)); lastYield = performance.now();
    }
  }
  const end = enc.flush(); if (end.length) parts.push(end);
  return new Blob(parts, { type: 'audio/mpeg' });
}

let outFile = null;
$('export').onclick = async () => {
  const btn = $('export'), prog = $('progress'), bar = prog.firstElementChild;
  stopPlayback();
  btn.disabled = true; prog.hidden = false; bar.style.width = '0%'; $('result').hidden = true;
  try {
    const mp3 = $('fmt').value === 'mp3';
    await new Promise((r) => setTimeout(r)); // let the UI paint
    const sel = renderSelection();
    // MP3 at sample rates below 32 kHz (MPEG-2) tops out at 160 kbps
    const kbps = sel.sr < 32000 ? Math.min(+$('bitrate').value, 160) : +$('bitrate').value;
    const blob = mp3 ? await encodeMp3(sel, kbps, (p) => (bar.style.width = p * 100 + '%')) : encodeWav(sel);
    bar.style.width = '100%';
    const fname = safeName($('name').value) + (mp3 ? '.mp3' : '.wav');
    outFile = new File([blob], fname, { type: blob.type });
    if (ed.url) URL.revokeObjectURL(ed.url);
    ed.url = URL.createObjectURL(blob);
    $('result-audio').src = ed.url;
    $('download').href = ed.url; $('download').download = fname;
    $('result-name').textContent = `${fname} · ${(blob.size / 1048576).toFixed(2)} MB · ${fmt(sel.n / sel.sr)} · ${sel.chs === 1 ? 'mono' : 'stereo'}${mp3 ? ' · ' + kbps + ' kbps' : ''}`;
    $('share').hidden = !(navigator.canShare && navigator.canShare({ files: [outFile] }));
    $('result').hidden = false;
    $('result').scrollIntoView({ behavior: 'smooth', block: 'nearest' });
  } catch (e) {
    notify('Export failed: ' + e.message, { error: true });
  } finally {
    btn.disabled = false; setTimeout(() => (prog.hidden = true), 400);
  }
};
/* Share is a separate tap because iOS only allows the share sheet right after a user gesture,
   and encoding can take longer than that gesture stays valid. */
$('share').onclick = async () => {
  try { await navigator.share({ files: [outFile], title: outFile.name }); }
  catch (e) { if (e.name !== 'AbortError') notify('Sharing failed – use Download instead.', { error: true }); }
};

/* =====================================================================
   MERGE
   Pieces are decoded one at a time (memory stays flat) and streamed straight into the MP3 encoder.
   Pieces cut from the same recording carry their position in it, so they're lined up sample-exactly
   inside their overlap and blended there: no gap, no repeat, no click.
   ===================================================================== */
const mg = { items: [], out: null };

function showOnly(id) { for (const v of ['view-home', 'view-edit', 'view-merge']) $(v).hidden = v !== id; window.scrollTo(0, 0); }
function openMerge() { stopPlayback(); mg.items = []; $('m-result').hidden = true; $('merge-picker').hidden = true; showOnly('view-merge'); renderMerge(); }
function closeMerge() { showOnly('view-home'); renderLibrary(); }
$('open-merge').onclick = openMerge;
$('merge-back').onclick = closeMerge;

function pieceLink(a, b) { // how piece b follows piece a, when both come from the same recording
  if (!a.src || a.src !== b.src) return null;
  return a.offset + a.duration - b.offset; // >0 overlap seconds, <0 gap
}
function renderMerge() {
  const ol = $('merge-list'); ol.innerHTML = '';
  mg.items.forEach((it, i) => {
    const li = document.createElement('li');
    const meta = document.createElement('div'); meta.className = 'meta';
    const nm = document.createElement('div'); nm.className = 'nm'; nm.textContent = `${i + 1}. ${it.name}`;
    const sub = document.createElement('div'); sub.className = 'hint';
    sub.textContent = `${fmt(it.duration, 0)} · ${it.channels === 1 ? 'mono' : 'stereo'}`;
    meta.append(nm, sub);
    const mk = (txt, label, fn, dis) => { const b = document.createElement('button'); b.className = 'del'; b.textContent = txt; b.setAttribute('aria-label', label); b.disabled = !!dis; b.onclick = fn; return b; };
    li.append(meta,
      mk('↑', 'Move up', () => { [mg.items[i - 1], mg.items[i]] = [mg.items[i], mg.items[i - 1]]; renderMerge(); }, i === 0),
      mk('↓', 'Move down', () => { [mg.items[i + 1], mg.items[i]] = [mg.items[i], mg.items[i + 1]]; renderMerge(); }, i === mg.items.length - 1),
      mk('✕', 'Remove', () => { mg.items.splice(i, 1); renderMerge(); }));
    ol.append(li);
  });
  // tell the user how each join will behave
  const notes = [];
  for (let i = 1; i < mg.items.length; i++) {
    const d = pieceLink(mg.items[i - 1], mg.items[i]);
    if (d === null) notes.push(`Join ${i}: different recordings, joined end to start with a short crossfade.`);
    else if (d >= 0.2) notes.push(`Join ${i}: ✓ overlaps by ${d.toFixed(1)} s, will be aligned exactly.`);
    else if (d > -0.05) notes.push(`Join ${i}: ✓ pieces touch, will be joined seamlessly.`);
    else notes.push(`Join ${i}: ⚠ ${fmt(-d, 0)} of the original is missing between these pieces. Import the part in between, or it will be skipped.`);
  }
  $('merge-warn').innerHTML = ''; notes.forEach((t) => { const p = document.createElement('div'); p.textContent = t; $('merge-warn').append(p); });
  $('merge-go').disabled = mg.items.length < 2;
  $('merge-empty').hidden = mg.items.length > 0;
}

$('merge-add-lib').onclick = async () => {
  const pk = $('merge-picker');
  if (!pk.hidden) { pk.hidden = true; return; }
  const all = (await dbAll()).sort((x, y) => y.created - x.created);
  pk.innerHTML = '';
  if (!all.length) pk.innerHTML = '<li class="hint">Your library is empty. Use “Import a file”.</li>';
  for (const it of all) {
    const li = document.createElement('li');
    const meta = document.createElement('div'); meta.className = 'meta';
    meta.innerHTML = '<div class="nm"></div><div class="hint"></div>';
    meta.firstChild.textContent = it.name; meta.lastChild.textContent = fmt(it.duration, 0);
    const add = document.createElement('button'); add.className = 'btn small'; add.textContent = 'Add';
    add.onclick = () => { mg.items.push(it); renderMerge(); };
    li.append(meta, add); pk.append(li);
  }
  pk.hidden = false;
};
$('merge-import').addEventListener('change', async (e) => {
  const f = e.target.files[0]; e.target.value = '';
  if (!f) return;
  try { const it = await importFile(f); if (it) { delete it._buf; mg.items.push(it); renderMerge(); } }
  catch (err) { busy.hide(); stage(null); notify('Couldn’t import that file: ' + (err && err.message || 'unsupported format') + '.', { error: true }); }
});

/* Streams Int16 PCM into lamejs without ever holding the whole mix in memory. */
function makeMp3Stream(chs, sr, kbps) {
  const enc = new lamejs.Mp3Encoder(chs, sr, kbps), parts = [], BLOCK = 1152 * 8;
  let last = performance.now();
  const i16 = (src, a, b) => { const o = new Int16Array(b - a); for (let i = 0; i < o.length; i++) { const s = clamp(src[a + i], -1, 1); o[i] = s < 0 ? s * 0x8000 : s * 0x7fff; } return o; };
  return {
    async feed(ch, from, to, onFrac) {
      for (let i = from; i < to; i += BLOCK) {
        const j = Math.min(to, i + BLOCK);
        const out = chs === 2 ? enc.encodeBuffer(i16(ch[0], i, j), i16(ch[1], i, j)) : enc.encodeBuffer(i16(ch[0], i, j));
        if (out.length) parts.push(out);
        if (performance.now() - last > 30) { if (onFrac) onFrac((i - from) / Math.max(1, to - from)); await new Promise((r) => setTimeout(r)); last = performance.now(); }
      }
    },
    finish() { const e = enc.flush(); if (e.length) parts.push(e); return new Blob(parts, { type: 'audio/mpeg' }); },
  };
}
function channelsOf(buf, chs) {
  const L = buf.getChannelData(0), R = buf.numberOfChannels > 1 ? buf.getChannelData(1) : L;
  if (chs === 1) { if (R === L) return [L]; const m = new Float32Array(L.length); for (let i = 0; i < m.length; i++) m[i] = (L[i] + R[i]) / 2; return [m]; }
  return [L, R];
}

async function mergeAll(items, { kbps, mono, xfSec }, progress) {
  const sameSrc = items.every((i) => i.src && i.src === items[0].src);
  if (sameSrc) items = [...items].sort((x, y) => x.offset - y.offset); // original order, whatever order they were added in
  const chs = mono || items.some((i) => (i.channels || 2) === 1) ? 1 : 2;
  let sr = 48000; for (const it of items) sr = Math.min(sr, pickRate(it.duration, it.channels || 2, it.rate || 48000));
  const kb = sr < 32000 ? Math.min(kbps, 160) : kbps;
  const stream = makeMp3Stream(chs, sr, kb), N = items.length;
  const xfFor = (a, b) => { const d = pieceLink(a, b); return d !== null && d > -0.05 ? Math.max(0.02, Math.min(0.25, d)) : xfSec; };
  let tail = null, tailEndAbs = 0, prev = null, total = 0;

  for (let i = 0; i < N; i++) {
    const it = items[i];
    stage(`merging piece ${i + 1} of ${N}`);
    progress((i + 0.05) / N, `Piece ${i + 1} of ${N}: decoding…`);
    let buf = await decode(it.blob, it, sr, true);
    const ch = channelsOf(buf, chs), n = ch[0].length; buf = null;
    const nextXf = i < N - 1 ? Math.round(xfFor(it, items[i + 1]) * sr) : 0;
    let start = 0;
    if (i > 0) {
      const xf = tail[0].length, link = pieceLink(prev, it);
      // aligned: the new piece's samples for the tail's time span, found from their positions in the original
      let a = 0, aligned = false;
      if (link !== null && link > 0.001) {
        const idx = Math.round((tailEndAbs - xf / sr - it.offset) * sr);
        if (idx >= 0 && idx + xf <= n) { a = idx; aligned = true; }
      }
      if (xf > 0 && a + xf <= n) {
        const mix = ch.map((c, k) => { const o = new Float32Array(xf), t0 = tail[k];
          for (let j = 0; j < xf; j++) { const t = j / xf; o[j] = aligned ? t0[j] * (1 - t) + c[a + j] * t
            : t0[j] * Math.cos(t * Math.PI / 2) + c[a + j] * Math.sin(t * Math.PI / 2); } // equal-power for unrelated audio
          return o; });
        await stream.feed(mix, 0, xf); total += xf; start = a + xf;
      } else start = a;
    }
    const end = Math.max(start, n - nextXf);
    await stream.feed(ch, start, end, (f) => progress((i + 0.1 + 0.9 * f) / N, `Piece ${i + 1} of ${N}: encoding…`));
    total += end - start;
    if (i < N - 1) { tail = ch.map((c) => c.slice(end)); tailEndAbs = it.offset + n / sr; }
    prev = it;
  }
  progress(1, 'Finishing…');
  return { blob: stream.finish(), sr, chs, kb, seconds: total / sr, reordered: sameSrc };
}

$('merge-go').onclick = async () => {
  if (mg.items.length < 2) return;
  const btn = $('merge-go'); btn.disabled = true; $('m-result').hidden = true;
  busy.show('Merging');
  try {
    const r = await mergeAll(mg.items, { kbps: +$('m-bitrate').value, mono: $('m-mono').checked, xfSec: +$('m-xf').value },
      (f, t) => busy.set(t, f));
    stage(null);
    const name = `Merged ${stamp()}`, fname = safeName(name) + '.mp3';
    mg.out = { file: new File([r.blob], fname, { type: 'audio/mpeg' }), name, seconds: r.seconds, chs: r.chs, sr: r.sr };
    if (mg.url) URL.revokeObjectURL(mg.url);
    mg.url = URL.createObjectURL(r.blob);
    $('m-audio').src = mg.url; $('m-download').href = mg.url; $('m-download').download = fname;
    $('m-name').textContent = `${fname} · ${(r.blob.size / 1048576).toFixed(1)} MB · ${fmt(r.seconds, 0)} · ${r.chs === 1 ? 'mono' : 'stereo'} · ${r.kb} kbps`;
    $('m-share').hidden = !(navigator.canShare && navigator.canShare({ files: [mg.out.file] }));
    $('m-saved').textContent = ''; $('m-save').disabled = false;
    $('m-result').hidden = false;
    busy.hide();
    $('m-result').scrollIntoView({ behavior: 'smooth', block: 'nearest' });
  } catch (err) {
    busy.hide(); stage(null);
    notify('Merge failed: ' + (err && err.message || 'unknown error'), { error: true });
  } finally { btn.disabled = mg.items.length < 2; }
};
$('m-share').onclick = async () => {
  try { await navigator.share({ files: [mg.out.file], title: mg.out.file.name }); }
  catch (e) { if (e.name !== 'AbortError') notify('Sharing failed – use Download instead.', { error: true }); }
};
$('m-save').onclick = async () => {
  const o = mg.out; if (!o) return;
  const item = { id: Date.now() + '-' + Math.random().toString(36).slice(2, 7), name: o.name, created: Date.now(),
                 blob: o.file, duration: o.seconds, channels: o.chs, rate: o.sr, src: '', offset: 0 };
  try { await dbPut(item); $('m-saved').textContent = 'Saved to your library.'; $('m-save').disabled = true; }
  catch (_) { notify('Couldn’t save to device storage.', { error: true }); }
};

/* ---------- boot ---------- */
$('ver').textContent = 'v' + APP_VERSION;
reportCrash();
renderLibrary();
if ('serviceWorker' in navigator && location.protocol.startsWith('http')) {
  navigator.serviceWorker.register('sw.js').catch(() => {});
}
