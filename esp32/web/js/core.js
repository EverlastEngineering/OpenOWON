/* OpenOWON Link page: the pure parts (no DOM), tested by esp32/web/test/run.js
 * under JavaScriptCore (scripts/test-web.sh). Everything hangs off OO. */
var OO = (typeof globalThis !== 'undefined' ? globalThis : this).OO || {};
(typeof globalThis !== 'undefined' ? globalThis : this).OO = OO;

/* ---- SI formatting ------------------------------------------------------- */
/* Whether a part of the page that needs `need` shows, given the host's caps.
 * The ESP32 sends no caps: everything shows. The desktop live view sends
 * { wifi: false, install: false }. A leading ! inverts (a desktop-only note). */
OO.needsMet = function (need, caps) {
  var neg = need.charAt(0) === '!', key = neg ? need.slice(1) : need;
  var have = !caps || caps[key] !== false;
  return neg ? !have : have;
};

OO.PFX = [[1e9, 'G'], [1e6, 'M'], [1e3, 'k'], [1, ''], [1e-3, 'm'], [1e-6, 'µ'], [1e-9, 'n'], [1e-12, 'p']];
OO.pfxOf = function (a, noSI) {
  if (noSI || !a || !isFinite(a)) return [1, ''];
  for (var i = 0; i < OO.PFX.length; i++) if (a >= OO.PFX[i][0] * 0.9995) return OO.PFX[i];
  return OO.PFX[OO.PFX.length - 1];
};
/* [number text, prefix]: sig significant digits */
OO.si = function (v, sig, noSI, dp) {
  if (!isFinite(v)) return ['—', ''];
  if (noSI) return [v.toFixed(dp == null ? 2 : dp), ''];
  var p = OO.pfxOf(Math.abs(v)), x = v / p[0];
  var dec = Math.max(0, sig - 1 - Math.floor(Math.log10(Math.abs(x) || 1)));
  return [x.toFixed(dec), p[1]];
};
OO.sic = function (v, noSI) {
  if (noSI) return String(+v.toPrecision(3));
  var p = OO.pfxOf(Math.abs(v));
  return (+(v / p[0]).toPrecision(3)) + p[1];
};

/* ---- statistics over a slice --------------------------------------------- */
OO.stats = function (arr, times) {
  var n = 0, s = 0, s2 = 0, mn = Infinity, mx = -Infinity, sx = 0, sxx = 0, sxy = 0, t0 = times ? times[0] : 0;
  var vals = [];
  for (var k = 0; k < arr.length; k++) {
    var y = arr[k];
    if (!isFinite(y)) continue;
    var x = times ? (times[k] - t0) / 1000 : k;
    n++; s += y; s2 += y * y; if (y < mn) mn = y; if (y > mx) mx = y;
    sx += x; sxx += x * x; sxy += x * y; vals.push(y);
  }
  if (!n) return { n: 0, mean: NaN, sd: NaN, min: NaN, max: NaN, pp: NaN, rms: NaN, med: NaN, slope: NaN, icpt: NaN, vals: vals };
  var m = s / n, q = 0;
  for (var i = 0; i < vals.length; i++) q += (vals[i] - m) * (vals[i] - m);
  var den = n * sxx - sx * sx, slope = den ? (n * sxy - sx * s) / den : 0;
  var sorted = vals.slice().sort(function (a, b) { return a - b; });
  var med = n % 2 ? sorted[(n - 1) / 2] : (sorted[n / 2 - 1] + sorted[n / 2]) / 2;
  return { n: n, mean: m, sd: Math.sqrt(q / n), min: mn, max: mx, pp: mx - mn, rms: Math.sqrt(s2 / n),
           med: med, slope: slope, icpt: (s - slope * sx) / n, vals: vals };
};

/* Rolling mean and sigma over the last w values ending at each index (prefix sums). */
OO.rolling = function (arr, w) {
  var n = arr.length, P = new Float64Array(n + 1), Q = new Float64Array(n + 1), C = new Float64Array(n + 1);
  var c0 = 0;
  for (var i = 0; i < n; i++) if (isFinite(arr[i])) { c0 = arr[i]; break; }
  for (var i2 = 0; i2 < n; i2++) {
    var ok = isFinite(arr[i2]), d = ok ? arr[i2] - c0 : 0;
    P[i2 + 1] = P[i2] + d; Q[i2 + 1] = Q[i2] + d * d; C[i2 + 1] = C[i2] + (ok ? 1 : 0);
  }
  return function (i) {
    var i1 = i + 1, i0 = Math.max(0, i1 - w), k = C[i1] - C[i0];
    if (!k) return [NaN, NaN];
    var m = (P[i1] - P[i0]) / k, v = (Q[i1] - Q[i0]) / k - m * m;
    return [c0 + m, Math.sqrt(Math.max(v, 0))];
  };
};

/* ---- axis scales --------------------------------------------------------- */
OO.nice = function (lo, hi, n) {
  if (!(hi > lo)) { var d = Math.abs(lo) * 1e-3 || 1e-9; lo -= d; hi += d; }
  var raw = (hi - lo) / n, p = Math.pow(10, Math.floor(Math.log10(raw))), r = raw / p;
  var m = r < 1.5 ? 1 : r < 3.5 ? 2 : r < 7.5 ? 5 : 10, st = m * p;
  var k0 = Math.floor(lo / st), k1 = Math.ceil(hi / st), ms = st / (m === 2 ? 4 : 5), ticks = [], minor = [];
  for (var k = k0; k <= k1; k++) ticks.push(+(k * st).toPrecision(12));
  for (var j = Math.round(k0 * st / ms); j * ms <= k1 * st + ms * 1e-6; j++) minor.push(j * ms);
  return { lo: k0 * st, hi: k1 * st, ticks: ticks, minor: minor, step: st };
};
OO.linScale = function (lo, hi, n, a, b, noSI) {
  var t = OO.nice(lo, hi, n), pf = OO.pfxOf(Math.max(Math.abs(t.lo), Math.abs(t.hi)), noSI);
  var dec = Math.max(0, Math.ceil(-Math.log10(t.step / pf[0]) - 1e-9));
  t.log = false; t.pf = pf; t.labelled = t.ticks;
  t.map = function (v) { return a + (v - t.lo) / (t.hi - t.lo) * (b - a); };
  t.lab = function (v) { return (v / pf[0]).toFixed(dec); };
  return t;
};
OO.logScale = function (lo, hi, a, b, tight, noSI) {
  var l0 = Math.log10(lo), l1 = Math.log10(hi);
  if (tight) { var pad = Math.max((l1 - l0) * 0.06, 0.02); l0 -= pad; l1 += pad; }
  else { l0 = Math.floor(l0); l1 = Math.ceil(l1); if (l1 - l0 < 1) l1 = l0 + 1; }
  var ticks = [], minor = [], labelled = [], dec = l1 - l0;
  for (var d = Math.floor(l0); d <= Math.ceil(l1); d++) for (var m = 1; m < 10; m++) {
    var v = m * Math.pow(10, d), lv = Math.log10(v);
    if (lv < l0 - 1e-9 || lv > l1 + 1e-9) continue;
    if (m === 1) { ticks.push(v); labelled.push(v); }
    else { minor.push(v); if (dec <= 2.2 && (m === 2 || m === 5)) labelled.push(v); }
  }
  return { lo: Math.pow(10, l0), hi: Math.pow(10, l1), ticks: ticks, minor: minor, labelled: labelled, log: true,
           map: function (v) { return a + (Math.log10(Math.max(v, 1e-300)) - l0) / (l1 - l0) * (b - a); },
           lab: function (v) { return OO.sic(v, noSI); } };
};
OO.timeScale = function (ta, tb, a, b, elapsed, clock) {
  var span = Math.max(tb - ta, 1e-3), steps = [0.1, 0.2, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 900, 1800, 3600, 7200];
  var st = 7200, most = Math.max(2, Math.min(8, Math.floor(Math.abs(b - a) / 80)));   /* a label needs ~80 px */
  for (var i = 0; i < steps.length; i++) if (span / steps[i] <= most) { st = steps[i]; break; }
  var ms = st >= 60 && st % 60 === 0 && st <= 120 ? st / 4 : st / 5, ticks = [], minor = [];
  for (var k = Math.ceil(ta / st); k * st <= tb + 1e-9; k++) ticks.push(k * st);
  for (var j = Math.ceil(ta / ms); j * ms <= tb + 1e-9; j++) minor.push(j * ms);
  return { ticks: ticks, minor: minor, step: st, labelled: ticks,
           map: function (t) { return a + (t - ta) / (tb - ta || 1) * (b - a); },
           lab: function (t) {
             if (elapsed) return st < 1 ? t.toFixed(1) : (t >= 600 && st >= 60 ? Math.floor(t / 60) + ':' + String(Math.round(t % 60)).padStart(2, '0') : t.toFixed(0));
             return clock ? clock(t, st < 1) : String(t);
           } };
};

/* ---- the C3's binary readings frame (esp32/lib/ring) ---------------------- */
OO.decodeFrame = function (buf) {
  var dv = new DataView(buf), out = [];
  if (dv.byteLength < 7 || dv.getUint8(0) !== 1) return out;
  var seq = dv.getUint32(1, true), n = dv.getUint16(5, true), o = 7;
  for (var i = 0; i < n && o + 10 <= dv.byteLength; i++, o += 10) {
    var step = dv.getUint8(o + 9);
    if (i) seq += step;
    out.push({ seq: seq >>> 0, v: dv.getFloat32(o, true), sec: dv.getFloat32(o + 4, true), flags: dv.getUint8(o + 8), gap: step === 255 });
  }
  return out;
};

/* ---- the meter's lines ----------------------------------------------------- */
OO.parseState = function (raw) {
  var o = {};
  (raw || '').split(';').forEach(function (kv) { var i = kv.indexOf('='); if (i > 0) o[kv.slice(0, i)] = kv.slice(i + 1); });
  return o;
};
/* SYST:SETT:LIST?: name|type|value|text|options;... */
OO.parseSettings = function (raw) {
  return (raw || '').split(';').filter(Boolean).map(function (e) {
    var f = e.split('|');
    var d = { name: f[0], type: f[1], value: +f[2], text: f[3] || '', options: [] };
    if (d.type === 'E') d.options = (f[4] || '').split('/');
    if (d.type === 'I') { var r = (f[4] || '0/0/1').split('/').map(Number); d.min = r[0]; d.max = r[1]; d.step = r[2] || 1; }
    return d;
  });
};
/* Readings newer than the newest held (seq after `held`): a reconnect's
 * backlog repeats what the page has. A batch that ends below `held` is a
 * new session (the meter restarted, numbering from 0): all of it is new. */
OO.freshItems = function (items, held) {
  if (held < 0 || !items.length || items[items.length - 1].seq < held) return items;
  return items.filter(function (it) { return it.seq > held; });
};
/* The first index whose time is >= cut (times ascending); times.length if none. */
OO.keepAfter = function (times, cut) {
  var lo = 0, hi = times.length;
  while (lo < hi) { var m = (lo + hi) >> 1; if (times[m] < cut) lo = m + 1; else hi = m; }
  return lo;
};
/* ---- the meter's clock ----------------------------------------------------
 * The meter keeps local wall-clock time (no zone, whole seconds) and answers
 * SYST:DATE? "y,m,d" and SYST:TIME? "h,m,s", or 0,0,0 while unset. */
/* A settings action that needs a yes first: the question, or null. */
OO.actionConfirm = function (name) {
  if (name === 'defaults') return 'Load the meter\'s default settings?';
  if (name === 'power_off') return 'Switch the meter off?\n\nIt comes back on with its power button.';
  return null;
};
OO.CLOCK_QUIET = 2;        /* s: closer than this, leave it */
OO.CLOCK_ASK = 300;        /* s: further than this, ask: another zone, DST, a wrong date */
function clockTriple(r) {
  var m = /^\s*(-?\d+),(-?\d+),(-?\d+)\s*$/.exec(r == null ? '' : String(r));
  return m ? [+m[1], +m[2], +m[3]] : null;
}
OO.clockPlan = function (dateReply, timeReply, now) {
  var d = clockTriple(dateReply), t = clockTriple(timeReply);
  if (!d || !t) return { act: 'error', diff: 0 };
  var dz = !d[0] && !d[1] && !d[2], tz = !t[0] && !t[1] && !t[2];
  if (dz && tz) return { act: 'set', diff: 0 };          /* not set */
  if (dz) return { act: 'error', diff: 0 };              /* a time without a date: don't guess */
  var m = new Date(d[0], d[1] - 1, d[2], t[0], t[1], t[2]);
  var diff = Math.round((m.getTime() - now.getTime()) / 1000), a = Math.abs(diff);
  return { act: a <= OO.CLOCK_QUIET ? 'none' : a <= OO.CLOCK_ASK ? 'set' : 'ask', diff: diff };
};
/* The clock row's text from SYST:DATE?/TIME? replies, as the meter's list
 * shows it (lib/app/menu.c): "YYYY-MM-DD HH:MM", or null to leave the row. */
OO.clockText = function (dateReply, timeReply) {
  var d = clockTriple(dateReply), t = clockTriple(timeReply);
  if (!d || !t) return null;
  if (!d[0] && !d[1] && !d[2] && !t[0] && !t[1] && !t[2]) return 'NOT SET';
  var p = function (v) { return (v < 10 ? '0' : '') + v; };
  return d[0] + '-' + p(d[1]) + '-' + p(d[2]) + ' ' + p(t[0]) + ':' + p(t[1]);
};
/* Time first: each command keeps the other half of the meter's clock, so
 * date first could let the meter's own midnight fall between the two. */
OO.clockCmds = function (now) {
  return ['SYST:TIME ' + now.getHours() + ',' + now.getMinutes() + ',' + now.getSeconds(),
          'SYST:DATE ' + now.getFullYear() + ',' + (now.getMonth() + 1) + ',' + now.getDate()];
};
/* Not in the last 3 s of a day: the date and the time go as two commands. */
OO.clockSafe = function (now) { return !(now.getHours() === 23 && now.getMinutes() === 59 && now.getSeconds() >= 57); };
/* ms to the next whole second: the meter takes whole seconds, so a set sent
 * then is out by the link's delay only, not up to a second more. */
OO.clockDelay = function (now) { var ms = now.getMilliseconds(); return ms ? 1000 - ms : 0; };
OO.clockDiffText = function (diff) {
  var a = Math.abs(Math.round(diff)), t;
  if (a < 60) t = a + ' s';
  else if (a < 3600) t = Math.floor(a / 60) + ' min' + (a % 60 ? ' ' + (a % 60) + ' s' : '');
  else if (a < 86400) t = Math.floor(a / 3600) + ' h ' + Math.floor(a % 3600 / 60) + ' min';
  else { var dd = Math.floor(a / 86400); t = dd + (dd === 1 ? ' day ' : ' days ') + Math.floor(a % 86400 / 3600) + ' h'; }
  return t + (diff < 0 ? ' behind' : ' ahead');
};
/* What the page does with a plan: send the clock, say so, or ask first. */
OO.clockAction = function (p) {
  var r = { sync: false, toast: '', ask: '' };
  if (p.act === 'set') { r.sync = true; r.toast = p.diff ? 'Meter clock corrected by ' + OO.clockDiffText(p.diff).replace(/ (behind|ahead)$/, '') : 'Meter clock set from this device'; }
  else if (p.act === 'ask') r.ask = 'The meter\'s clock is ' + OO.clockDiffText(p.diff) + ' this device.';
  return r;
};
/* This device's time zone as a POSIX TZ string, for the Link's NTP setting
 * (issue #20; the meter keeps local time): the offsets through the year,
 * each change as "n-th (5: last) weekday of a month" at the local time it
 * happens. off(ms) is minutes east of UTC then (-getTimezoneOffset). A zone
 * that changes other than twice a year gets its offset at nowMs. */
OO.posixTZ = function (year, off, nowMs) {
  var p2 = function (n) { return (n < 10 ? '0' : '') + n; };
  var name = function (e) { var a = Math.abs(e); return '<' + (e < 0 ? '-' : '+') + p2(a / 60 | 0) + (a % 60 ? p2(a % 60) : '') + '>'; };
  var west = function (e) { var a = Math.abs(e); return (e > 0 ? '-' : '') + (a / 60 | 0) + (a % 60 ? ':' + p2(a % 60) : ''); };
  var fixed = function () { var e = off(nowMs); return name(e) + west(e); };
  var H = 3600e3, end = Date.UTC(year + 1, 0, 1), ch = [], prev = off(Date.UTC(year, 0, 1));
  for (var t = Date.UTC(year, 0, 1) + H; t <= end; t += H) {
    var o = off(t);
    if (o === prev) continue;
    var at = t;
    while (at - 60e3 > t - H && off(at - 60e3) === o) at -= 60e3;   /* to the minute */
    ch.push({ t: at, from: prev, to: o });
    prev = o;
  }
  if (ch.length !== 2 || ch[0].from !== ch[1].to || ch[0].to !== ch[1].from) return fixed();
  var on = ch[0].to > ch[0].from ? ch[0] : ch[1], back = on === ch[0] ? ch[1] : ch[0], std = on.from, dst = on.to;
  var rule = function (c) {
    var l = new Date(c.t + c.from * 60e3), d = l.getUTCDate();           /* the wall clock as it changes */
    var dim = new Date(Date.UTC(l.getUTCFullYear(), l.getUTCMonth() + 1, 0)).getUTCDate();
    var h = l.getUTCHours(), mi = l.getUTCMinutes();
    return ',M' + (l.getUTCMonth() + 1) + '.' + (d + 7 > dim ? 5 : Math.ceil(d / 7)) + '.' + l.getUTCDay() +
      (h === 2 && !mi ? '' : '/' + h + (mi ? ':' + p2(mi) : ''));
  };
  return name(std) + west(std) + name(dst) + (dst - std === 60 ? '' : west(dst)) + rule(on) + rule(back);
};
/* Zones by place for the NTP setting (issue #35, 0.2.2-rc2 R10), each as
 * OO.posixTZ writes it there, so "This device's" finds its entry. US:
 * second Sunday of March to first of November; EU: last Sunday of March to
 * last of October, 01:00 UTC; Sydney and Auckland: summer at new year. */
OO.TZ = [
  ['Hawaii', '<-10>10'], ['US Pacific (Los Angeles)', '<-08>8<-07>,M3.2.0,M11.1.0'], ['US Arizona (Phoenix)', '<-07>7'],
  ['US Mountain (Denver)', '<-07>7<-06>,M3.2.0,M11.1.0'], ['US Central (Chicago)', '<-06>6<-05>,M3.2.0,M11.1.0'],
  ['US & Canada Eastern (New York, Toronto)', '<-05>5<-04>,M3.2.0,M11.1.0'], ['Brazil (São Paulo)', '<-03>3'], ['UTC', '<+00>0'],
  ['UK (London)', '<+00>0<+01>,M3.5.0/1,M10.5.0'], ['Central Europe (Paris, Berlin)', '<+01>-1<+02>,M3.5.0,M10.5.0/3'],
  ['Eastern Europe (Athens, Kyiv)', '<+02>-2<+03>,M3.5.0/3,M10.5.0/4'], ['Moscow, Istanbul', '<+03>-3'], ['Gulf (Dubai)', '<+04>-4'],
  ['India', '<+0530>-5:30'], ['China, Singapore', '<+08>-8'], ['Japan, Korea', '<+09>-9'],
  ['Australia Eastern (Sydney)', '<+10>-10<+11>,M10.1.0,M4.1.0/3'], ['New Zealand', '<+12>-12<+13>,M9.5.0,M4.1.0/3']];
/* A stored zone -> its entry, or -1 (Other). */
OO.tzFind = function (s) {
  s = String(s).trim();
  if (/^(utc|gmt)0?$/i.test(s)) s = '<+00>0';
  for (var i = 0; i < OO.TZ.length; i++) if (OO.TZ[i][1] === s) return i;
  return -1;
};
/* A POSIX zone in words: "UTC−5, daylight saving" (POSIX counts west). */
OO.tzText = function (s) {
  var m = /^(?:<[^>]*>|[A-Za-z]+)(-?)(\d+(?::\d\d)?)(.*)$/.exec(String(s).trim());
  if (!m) return s;
  return 'UTC' + (/[1-9]/.test(m[2]) ? (m[1] ? '+' : '−') + m[2] : '') + (m[3] ? ', daylight saving' : '');
};
/* The Link's row (GET /api/status): firmware and name, and a word when the
 * backlog is off (no memory for it at start: issue #49). */
OO.linkLine = function (s) {
  return s.fw + ' · ' + s.node + '.local' + (s.backlog === 0 ? ' · readings not kept for a reload (low memory)' : '');
};
/* The Link's NTP status line (GET /api/ntp). */
OO.ntpText = function (s) {
  if (!s.on) return 'Off: the page sets the meter\'s clock from your device when it opens.';
  var ago = function (n) { return n < 90 ? n + ' s ago' : n < 5400 ? Math.round(n / 60) + ' min ago' : Math.round(n / 3600) + ' h ago'; };
  if (s.sync_s < 0) return s.running ? 'Asking ' + s.server + '…' : 'Waiting for a network: NTP runs while the Link is on your Wi-Fi.';
  return 'Synced ' + ago(s.sync_s) + '; ' + (s.set_s >= 0 ? 'meter set ' + ago(s.set_s) : 'meter not set yet (it needs OpenOWON running)') +
    '. Time in this zone: ' + s.time;
};
/* New releases on GitHub (issue #40, GET /api/release). What is newer, in
 * words ("Link and meter"), or '' if nothing: the Link offers only a part
 * whose file the release carries and whose version it could read. */
OO.releaseParts = function (r) {
  var n = r && r.newer || {};
  return n.link && n.meter ? 'Link and meter' : n.link ? 'Link' : n.meter ? 'meter' : '';
};
/* The banner's text, or '' (nothing newer). */
OO.releaseBanner = function (r) {
  var p = OO.releaseParts(r);
  return p && r.latest ? 'OpenOWON ' + r.latest + ' is available: ' + p : '';
};
/* The notes link, only an http(s) one (it goes in an href). */
OO.releaseNotes = function (r) { return r && /^https?:\/\/[^\s"'<>]+$/.test(r.notes || '') ? r.notes : ''; };
/* The ⚙ Updates status line. */
OO.releaseText = function (r) {
  var ago = function (n) { return n < 90 ? n + ' s ago' : n < 5400 ? Math.round(n / 60) + ' min ago' : n < 129600 ? Math.round(n / 3600) + ' h ago' : Math.round(n / 86400) + ' days ago'; };
  /* only Check now asks (issue #51): pending is it, waiting for the clock or checking */
  if (r.checking) return 'Checking…';
  if (r.pending) return r.clock ? 'Checking…' : 'Setting the Link\'s clock…';
  if (r.checked_s < 0) return 'Not checked yet.';
  return r.error ? 'Last check ' + ago(r.checked_s) + ' failed: ' + r.error + '.'
    : 'Checked ' + ago(r.checked_s) + ': ' + (OO.releaseParts(r) ? OO.releaseBanner(r) + '.' : 'up to date' + (r.latest ? ' (latest ' + r.latest + ').' : '.'));
};
/* One-click updates (issue #41). What the click updates next: the Link
 * first when both are newer, the meter only while it runs OpenOWON. */
OO.releaseNext = function (r, meterKind) {
  var n = r && r.newer || {};
  return n.link ? 'link' : n.meter && meterKind === 'ours' ? 'meter' : '';
};
OO.releaseAction = function (r, meterKind) {
  var p = OO.releaseNext(r, meterKind);
  return p ? 'Update the ' + (p === 'link' ? 'Link' : 'meter') + ' to ' + r.latest : '';
};
/* The job (GET /api/release "job"): running while it downloads, and while
 * the Link restarts into what it downloaded. */
OO.releaseJobActive = function (j) { return !!j && (j.state === 'fetching' || j.state === 'restarting'); };
OO.releaseJobPct = function (j) {
  if (!j) return 0;
  if (j.state === 'restarting' || j.state === 'installing') return 100;
  return j.size ? Math.min(100, Math.floor(j.got / j.size * 100)) : 0;
};
OO.releaseJobText = function (j) {
  if (!j || j.state === 'idle') return '';
  var what = (j.part === 'link' ? 'Link' : 'meter') + ' firmware ' + j.version, kb = function (n) { return Math.round(n / 1024); };
  if (j.state === 'fetching') return 'Downloading the ' + what + ': ' + OO.releaseJobPct(j) + '% (' + kb(j.got) + ' of ' + kb(j.size) + ' KB)';
  if (j.state === 'restarting') return 'The ' + what + ' is checked and selected: the Link is restarting, and this page reconnects.';
  if (j.state === 'installing') return 'The ' + what + ' is downloaded and checked: installing it on the meter.';
  return 'The ' + (j.part === 'link' ? 'Link' : 'meter') + ' update failed: ' + (j.error || 'no reason given') + '.';
};
/* The confirm before a meter update: what it erases, and that the meter stays on. */
OO.meterUpdateWarning = function (v) {
  return 'Update the meter to OpenOWON ' + v + '?\n\n' +
    'This erases the meter\'s settings, recordings and saved readings (every OpenOWON install does). Calibration is never touched.\n\n' +
    'Keep the meter switched on until it shows the new version (about a minute): the Link downloads the file, checks it, then installs it.';
};
OO.esc = function (s) { return String(s).replace(/[&<>"]/g, function (c) { return { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]; }); };
/* One settings row of the page's ⚙ panel. The clock row carries its own
 * sync button, set or not (it used to be patched in only when empty). */
OO.settingRow = function (d, label) {
  var esc = OO.esc, c;
  if (d.type === 'B') c = '<i class="tg' + (d.value ? ' on' : '') + '" data-n="' + d.name + '"></i>';
  else if (d.type === 'E' && d.options.length <= 4) c = '<div class="seg" data-n="' + d.name + '">' + d.options.map(function (o, i) { return '<span data-v="' + i + '"' + (i === d.value ? ' class="on"' : '') + '>' + esc(o) + '</span>'; }).join('') + '</div>';
  else if (d.type === 'E') c = '<select data-n="' + d.name + '">' + d.options.map(function (o, i) { return '<option value="' + i + '"' + (i === d.value ? ' selected' : '') + '>' + esc(o) + '</option>'; }).join('') + '</select>';
  else if (d.type === 'I') c = '<span class="val">' + esc(d.text) + '</span><input type="range" min="' + d.min + '" max="' + d.max + '" step="' + d.step + '" value="' + d.value + '" data-n="' + d.name + '">';
  else if (d.type === 'A') c = '<button class="btn" data-a="' + d.name + '">' + (d.name === 'defaults' ? 'Reset…' : 'Go') + '</button>';
  else c = '<span class="val" data-n="' + d.name + '">' + esc(d.text) + '</span>' + (d.name === 'clock' ? '<button class="btn" data-sync="1">Sync from this computer</button>' : '');
  return '<div class="row">' + esc(label) + '<span class="grow"></span>' + c + '</div>';
};
OO.nodeNameOk = function (n) { return /^[a-z0-9]([a-z0-9-]{0,22}[a-z0-9])?$/.test(n); };

/* fn (as FUNC? names it) -> quantity, unit, name */
OO.FN = {
  'VOLT': { q: 'U', unit: 'V', name: 'Voltage DC', conf: 'CONF:VOLT:DC', key: 'DC V', r: ['50 mV', '500 mV', '5 V', '50 V', '500 V', '1000 V'] },
  'VOLT AC': { q: 'U', unit: 'V', name: 'Voltage AC', conf: 'CONF:VOLT:AC', key: 'AC V', r: ['500 mV', '5 V', '50 V', '500 V', '750 V'] },
  'CURR': { q: 'I', unit: 'A', name: 'Current DC', conf: 'CONF:CURR:DC', key: 'DC A', r: ['500 µA', '5 mA', '50 mA', '500 mA', '5 A', '10 A'] },
  'CURR AC': { q: 'I', unit: 'A', name: 'Current AC', conf: 'CONF:CURR:AC', key: 'AC A', r: ['500 µA', '5 mA', '50 mA', '500 mA', '5 A', '10 A'] },
  'RES': { q: 'R', unit: 'Ω', name: 'Resistance', conf: 'CONF:RES', key: 'Ω', r: ['500 Ω', '5 kΩ', '50 kΩ', '500 kΩ', '5 MΩ', '50 MΩ'] },
  'CONT': { q: 'R', unit: 'Ω', name: 'Continuity', conf: 'CONF:CONT', key: '·)))', r: [] },
  'DIOD': { q: 'U', unit: 'V', name: 'Diode', conf: 'CONF:DIOD', key: '→|', r: [] },
  'CAP': { q: 'C', unit: 'F', name: 'Capacitance', conf: 'CONF:CAP', key: 'F', r: ['50 nF', '500 nF', '5 µF', '50 µF', '500 µF', '5 mF', '50 mF'] },
  'FREQ': { q: 'f', unit: 'Hz', name: 'Frequency', conf: 'CONF:FREQ', key: 'Hz', r: [] },
  'PER': { q: 'T', unit: 's', name: 'Period', conf: 'CONF:PER', key: 'Period', r: [] },
  'TEMP': { q: 'ϑ', unit: '°C', name: 'Temperature', conf: 'CONF:TEMP', key: '°C', r: [], noSI: true, dp: 2 },
};
OO.FN_ORDER = ['VOLT', 'VOLT AC', 'CURR', 'CURR AC', 'RES', 'CONT', 'DIOD', 'CAP', 'FREQ', 'PER', 'TEMP'];

/* What a firmware file is, from its bytes, so one file picker can offer the
 * one thing to do with it. The Link checks every file again (SHA-256 for
 * stock, the vector table for meter images) before it uses it.
 *   link       an ESP32 app image (the Link's update; its own web text says
 *              "OpenOWON", so this test comes first)
 *   link-full  an ESP32 image that isn't an app: the full image, for Flash Link
 *   openowon   a meter image with our version string
 *   stock      a meter image without it (the Link accepts only V4.9.1)
 *   unknown    anything else */
OO.fwKind = function (b) {
  function le32(i) { return (b[i] | b[i + 1] << 8 | b[i + 2] << 16 | b[i + 3] << 24) >>> 0; }
  function after(tag, ok) {
    var t = [], i, j;
    for (i = 0; i < tag.length; i++) t.push(tag.charCodeAt(i));
    outer: for (i = 0; i + t.length < b.length; i++) {
      for (j = 0; j < t.length; j++) if (b[i + j] !== t[j]) continue outer;
      var k = i + t.length, s = '';
      if (!ok(b[k])) continue;
      while (k < b.length && s.length < 24 && /[0-9A-Za-z.+_-]/.test(String.fromCharCode(b[k]))) s += String.fromCharCode(b[k++]);
      return s;
    }
    return null;
  }
  var digit = function (c) { return c >= 48 && c <= 57; };
  if (!b || b.length < 64) return { kind: 'unknown' };
  if (b[0] === 0xe9) {
    if (le32(32) !== 0xabcd5432) return { kind: 'link-full' };
    var lv = after('link-', digit);
    return { kind: 'link', version: lv ? 'link-' + lv : '' };
  }
  var sp = le32(0), rst = le32(4);
  if (sp > 0x20000000 && sp <= 0x2000c000 && sp % 4 === 0 && (rst & 1) && rst >= 0x08002800 && rst < 0x08040000) {
    var v = after('OpenOWON-', digit);
    return v ? { kind: 'openowon', version: v } : { kind: 'stock' };
  }
  return { kind: 'unknown' };
};

/* Where the way back (stock V4.9.1) is, for a Link that has none (#75):
 * the page shows it under "Way back to stock" while none is kept. */
OO.WAY_BACK_URL = 'https://github.com/halucinatedhex/OpenOWON/blob/main/firmware/XDM1041_OS_V4.9.1_20260111.bin';

/* The Update card for a chosen file (k from fwKind, its size in bytes, st:
 * the Link's status, wayback and ours). A line or two: what it is, what the
 * button does, the warning that matters; alternatives live in link.md (#47).
 *   act   the one button: install, wayback (choose stock first), restore,
 *         keep (as the way back), ota (update the Link), or none
 *   wire  offer the reset-wire box (the meter isn't running OpenOWON)
 * OpenOWON over OpenOWON installs without a way back kept; from stock or an
 * unknown meter the way back comes first, and putting stock back needs it
 * (issue #75; the Link checks the same, mupd_way_back_gate). */
OO.fwCard = function (k, size, st) {
  var kb = ' · ' + (size / 1024).toFixed(0) + ' KB';
  var erase = 'Erases the meter\'s settings, recordings and saved readings. Calibration is untouched.';
  if (k.kind === 'openowon') {
    if (!st.wayback && !st.ours) return { what: 'OpenOWON ' + k.version + ' for the meter' + kb, act: 'wayback',
      note: 'First, once: keep stock V4.9.1 as the way back (firmware/XDM1041_OS_V4.9.1_20260111.bin).' };
    return { what: 'OpenOWON ' + k.version + ' for the meter' + kb, act: 'install', wire: !st.ours,
      note: erase + (st.ours ? '' : ' Switch the meter off and on when asked.') + (st.wayback ? '' : ' No way back kept on this Link.') };
  }
  if (k.kind === 'stock') return st.wayback
    ? { what: 'OWON\'s stock firmware', act: 'restore', note: 'Already kept as the way back. Putting it back replaces OpenOWON.' }
    : { what: 'OWON\'s stock firmware', act: 'keep', note: 'Kept on the Link as the way back. Nothing is installed.' };
  if (k.kind === 'link') return { what: 'Link firmware ' + (k.version || '').replace(/^link-/, '') + kb, act: 'ota',
    note: 'Restarts the Link in about a minute. Wi-Fi settings are kept.' };
  if (k.kind === 'link-full') return { what: 'The Link\'s full image', bad: true,
    note: 'For the installer app\'s Flash Link. Here, choose OpenOWON-Link-…-c3-update.bin.' };
  return { what: 'Not a firmware file this page knows', bad: true,
    note: 'Choose a meter release (…-xdm1241.bin), a Link update (…-c3-update.bin) or stock V4.9.1.' };
};

/* The 2nd reading the meter will pair with a function (app_dual_on_fn):
 * DC with AC on volts and current, and Hz with AC. The page greys the rest
 * rather than send what the meter refuses. */
OO.dualChoices = function (fn) {
  return fn === 'VOLT' || fn === 'CURR' ? ['NONE', 'AC']
       : fn === 'VOLT AC' || fn === 'CURR AC' ? ['NONE', 'DC', 'FREQ'] : ['NONE'];
};
/* The 2nd reading as text, from the meter's dual= name and the value in the frame. */
OO.secText = function (dual, v) {
  var u = { 'VOLT': 'V DC', 'VOLT AC': 'V AC', 'CURR': 'A DC', 'CURR AC': 'A AC', 'FREQ': 'Hz', 'POW': 'W' }[dual] || '';
  if (!isFinite(v)) return '—';
  var p = OO.si(v, 5);
  return p[0] + ' ' + p[1] + u;
};

/* The display record's reading, for its style: 'over' for overload and
 * Open (red), 'low' for AC below 1% of the range (issue #71, dim), '' for a
 * number. */
OO.readingKind = function (text) {
  var t = String(text || '');
  return /overload|open/i.test(t) ? 'over' : t === 'LOW' ? 'low' : '';
};

/* The reading's minus apart from its digits: the page draws the sign in a
 * place of its own, hidden when there is none, so the digits don't move
 * sideways as a reading near zero changes sign (EEVblog #375, issue #26). */
OO.readingSign = function (text) {
  var t = String(text == null ? '' : text);
  return /^-[0-9.]/.test(t) ? { neg: true, body: t.slice(1) } : { neg: false, body: t };
};

/* *IDN? as people read it, without the serial number field (screenshots of
 * the page get shared): "OpenOWON 0.2.0-rc7 · XDM1241", "stock firmware
 * V4.3.0 · XDM1241". Like the installer app's describe_meter. */
OO.describeIdn = function (idn) {
  var f = String(idn || '').split(',');
  if (f.length < 4) return String(idn || '');
  var model = f[1].trim(), ver = f[3].trim();
  if (/^OpenOWON-/.test(ver)) return 'OpenOWON ' + ver.slice(9) + ' · ' + model;
  return 'stock firmware ' + ver + ' · ' + model;
};
