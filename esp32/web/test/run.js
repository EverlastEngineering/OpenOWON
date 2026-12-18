/* Tests for js/core.js, run under JavaScriptCore by scripts/test-web.sh
 * (osascript -l JavaScript). Prints "ok N" or throws with the failures. */
var fails = [], count = 0;
function eq(a, b, what) {
  count++;
  var ok = typeof a === 'number' && typeof b === 'number' ? Math.abs(a - b) <= 1e-9 * Math.max(1, Math.abs(b)) : JSON.stringify(a) === JSON.stringify(b);
  if (!ok) fails.push(what + ': got ' + JSON.stringify(a) + ', want ' + JSON.stringify(b));
}
function near(a, b, tol, what) { count++; if (!(Math.abs(a - b) <= tol)) fails.push(what + ': got ' + a + ', want ' + b); }
function yes(c, what) { count++; if (!c) fails.push(what); }

/* scales */
var t = OO.nice(0, 1, 5);
eq(t.ticks, [0, 0.2, 0.4, 0.6, 0.8, 1], 'nice(0,1,5) ticks');
var lg = OO.logScale(1500, 4e5, 0, 100, true);
yes(lg.labelled.indexOf(1e4) >= 0 && lg.labelled.indexOf(1e5) >= 0, 'log labels 10k and 100k');
yes(lg.lo < 1500 && lg.hi > 4e5, 'log range padded');
eq(OO.si(14312.7, 6), ['14.3127', 'k'], 'si 14312.7');
eq(OO.si(-0.0012347, 4), ['-1.235', 'm'], 'si negative milli');
eq(OO.sic(2000), '2k', 'sic 2000');

/* time axis: a label needs ~80 CSS px, so a phone-width plot gets fewer
 * (on an iPhone, 21:03:18 21:03:20 ... ran into each other, 2026-12-06) */
var tw = OO.timeScale(0, 10, 0, 1200, true);
yes(tw.labelled.length >= 5 && tw.labelled.length <= 11, 'time axis, wide: 5-11 labels (' + tw.labelled.length + ')');
var tn = OO.timeScale(0, 10, 0, 280, true);
yes(tn.labelled.length <= 4, 'time axis, phone width: at most 4 labels (' + tn.labelled.length + ')');
var gap = (tn.map(tn.labelled[1]) - tn.map(tn.labelled[0]));
yes(gap >= 70, 'time axis, phone width: labels 70+ px apart (' + gap.toFixed(0) + ')');

/* firmware files: one picker, the page says what it was given */
function fw(head, text, len) {
  var b = new Uint8Array(len || 4096), i;
  for (i = 0; i < head.length; i++) b[i] = head[i];
  if (text) for (i = 0; i < text.length; i++) b[1000 + i] = text.charCodeAt(i);
  return b;
}
function le(v) { return [v & 255, v >>> 8 & 255, v >>> 16 & 255, v >>> 24 & 255]; }
var meterHead = le(0x2000c000).concat(le(0x0800351d));
var k1 = OO.fwKind(fw(meterHead, 'xx OpenOWON-0.2.0-rc6\0 more'));
eq(k1.kind, 'openowon', 'fwKind: OpenOWON meter image'); eq(k1.version, '0.2.0-rc6', 'fwKind: its version');
eq(OO.fwKind(fw(le(0x20006350).concat(le(0x08002aad)), 'nothing of ours')).kind, 'stock', 'fwKind: stock meter image');
var app = [0xe9, 6, 2, 0x2f].concat(new Array(28).fill(0)).concat([0x32, 0x54, 0xcd, 0xab]);
var k3 = OO.fwKind(fw(app, 'OpenOWON-0.1.2 page text; link-0.2.0-rc6\0'));
eq(k3.kind, 'link', 'fwKind: Link update (the ESP check comes first)'); eq(k3.version, 'link-0.2.0-rc6', 'fwKind: Link version');
eq(OO.fwKind(fw([0xe9, 3, 2, 0x2f], 'link-0.2.0')).kind, 'link-full', 'fwKind: Link full image (not for the page)');
eq(OO.fwKind(fw([0x50, 0x4b, 3, 4], '')).kind, 'unknown', 'fwKind: a zip');
eq(OO.fwKind(fw(meterHead, '', 32)).kind, 'unknown', 'fwKind: too short');

/* the card for a chosen file: a line or two, warnings kept (#47: the owner
 * found 0.2.2-rc4's cards "super verbose") */
function card(k, st) { return OO.fwCard(k, 1288192, st || {}); }
var cl = card({ kind: 'link', version: 'link-0.2.2-rc4' });
eq(cl.what, 'Link firmware 0.2.2-rc4 · 1258 KB', 'card: Link, version and size');
yes(cl.note.indexOf('other way') < 0 && cl.note.indexOf('Flash Link') < 0, 'card: Link, no alternatives (those are in link.md)');
yes(cl.note.length < 90 && /Wi-Fi/.test(cl.note) && /minute/.test(cl.note), 'card: Link, short, Wi-Fi kept, about a minute: ' + cl.note);
eq(cl.act, 'ota', 'card: Link offers the update');
var co = card({ kind: 'openowon', version: '0.2.2' }, { wayback: true, ours: true });
yes(/settings, recordings and saved readings/.test(co.note) && /[Cc]alibration/.test(co.note), 'card: meter install warns: ' + co.note);
yes(!/off and on/.test(co.note) && !co.wire && co.act === 'install', 'card: OpenOWON running, no power switching');
var cs = card({ kind: 'openowon', version: '0.2.2' }, { wayback: true, ours: false });
yes(/off and on/.test(cs.note) && cs.wire && cs.act === 'install', 'card: from stock, off and on, the reset-wire box');
var cw = card({ kind: 'openowon', version: '0.2.2' }, { wayback: false });
yes(/way back/.test(cw.note) && /V4\.9\.1/.test(cw.note) && cw.act === 'wayback', 'card: the way back first: ' + cw.note);
/* issue #75: OpenOWON over OpenOWON needs no way back kept; from stock or an
 * unknown meter it does, and so does putting stock back */
var cn = card({ kind: 'openowon', version: '0.2.2' }, { wayback: false, ours: true });
yes(cn.act === 'install' && !cn.wire && !/off and on/.test(cn.note), 'card: ours without a way back installs: ' + cn.act);
yes(/No way back kept/.test(cn.note) && /[Cc]alibration/.test(cn.note), 'card: ours without, says none is kept: ' + cn.note);
var cx = card({ kind: 'openowon', version: '0.2.2' }, { wayback: false, ours: false });
eq(cx.act, 'wayback', 'card: stock without a way back: the way back first');
eq(OO.WAY_BACK_URL, 'https://github.com/halucinatedhex/OpenOWON/blob/main/firmware/XDM1041_OS_V4.9.1_20260111.bin', 'the way back\'s address');
var cr = card({ kind: 'stock' }, { wayback: true });
yes(/replaces OpenOWON/.test(cr.note) && cr.act === 'restore', 'card: putting stock back replaces OpenOWON: ' + cr.note);
var ck2 = card({ kind: 'stock' }, { wayback: false });
yes(/way back/.test(ck2.note) && ck2.act === 'keep', 'card: stock kept as the way back');
eq(card({ kind: 'stock' }, { wayback: false, ours: true }).act, 'keep', 'card: no restore without the way back, even over ours');
var cf = card({ kind: 'link-full' }), cu = card({ kind: 'unknown' });
yes(cf.bad && !cf.act && /c3-update/.test(cf.note), 'card: full image, refused, names the update file');
yes(cu.bad && !cu.act, 'card: unknown, refused');
[cl, co, cs, cw, cn, cx, cr, ck2, cf, cu].forEach(function (c) {
  yes(c.note.length <= 130 && c.note.indexOf('\n') < 0, 'card: a line or two (' + c.note.length + '): ' + c.note);
});

/* the 2nd reading: only what the meter pairs (app_dual_on_fn), and its text */
eq(OO.dualChoices('VOLT'), ['NONE', 'AC'], 'dual: DC volts offers AC');
eq(OO.dualChoices('VOLT AC'), ['NONE', 'DC', 'FREQ'], 'dual: AC volts offers DC and Hz');
eq(OO.dualChoices('CURR'), ['NONE', 'AC'], 'dual: DC current offers AC');
eq(OO.dualChoices('CURR AC'), ['NONE', 'DC', 'FREQ'], 'dual: AC current offers DC and Hz');
eq(OO.dualChoices('RES'), ['NONE'], 'dual: ohms offers none');
eq(OO.secText('VOLT AC', 0.0012346), '1.2346 mV AC', '2nd text: AC volts');
eq(OO.secText('VOLT', -2.5), '-2.5000 V DC', '2nd text: DC volts');
eq(OO.secText('FREQ', 50.02), '50.020 Hz', '2nd text: frequency');
eq(OO.secText('CURR AC', NaN), '—', '2nd text: no value yet');
eq(OO.readingKind('overload'), 'over', 'reading style: overload');
eq(OO.readingKind('Open'), 'over', 'reading style: open continuity');
eq(OO.readingKind('LOW'), 'low', 'reading style: AC below 1% of the range (issue #71)');
eq(OO.readingKind('0.00'), '', 'reading style: a number');
eq(OO.readingKind(undefined), '', 'reading style: nothing yet');
/* The sign has its own place, so the digits stay put as it comes and goes (EEVblog #375, issue #26) */
eq(OO.readingSign('-0.001'), { neg: true, body: '0.001' }, 'reading sign: negative');
eq(OO.readingSign('0.000'), { neg: false, body: '0.000' }, 'reading sign: zero');
eq(OO.readingSign('-.0012'), { neg: true, body: '.0012' }, 'reading sign: no leading zero');
eq(OO.readingSign('overload'), { neg: false, body: 'overload' }, 'reading sign: words keep their text');
eq(OO.readingSign('LOW'), { neg: false, body: 'LOW' }, 'reading sign: LOW');
eq(OO.readingSign('—'), { neg: false, body: '—' }, 'reading sign: nothing yet');
eq(OO.readingSign(undefined), { neg: false, body: '' }, 'reading sign: no text');

/* the meter's identity, without its serial number (screenshots get shared) */
eq(OO.describeIdn('OWON,XDM1241,0,OpenOWON-0.2.0-rc7'), 'OpenOWON 0.2.0-rc7 · XDM1241', 'idn: OpenOWON');
var stockIdn = OO.describeIdn('OWON,XDM1241,12345678,V4.3.0,3');
eq(stockIdn, 'stock firmware V4.3.0 · XDM1241', 'idn: stock');
yes(stockIdn.indexOf('12345678') < 0, 'idn: no serial number');
eq(OO.describeIdn(''), '', 'idn: none yet');

/* statistics */
var s = OO.stats([1, 2, 3, 4]);
eq(s.mean, 2.5, 'mean'); eq(s.med, 2.5, 'median'); near(s.sd, Math.sqrt(1.25), 1e-12, 'sd');
eq(s.min, 1, 'min'); eq(s.max, 4, 'max'); near(s.rms, Math.sqrt(7.5), 1e-12, 'rms');
var s2 = OO.stats([1, NaN, 3]);
eq(s2.n, 2, 'NaN skipped');
var arr = [], k;
for (k = 0; k < 200; k++) arr.push(Math.sin(k / 7) * 3 + k * 0.01);
var roll = OO.rolling(arr, 25), direct = OO.stats(arr.slice(150 - 24, 151));
near(roll(150)[0], direct.mean, 1e-9, 'rolling mean');
near(roll(150)[1], direct.sd, 1e-9, 'rolling sigma');

/* the C3's frame: the same bytes as test/test_link_ring */
var vec = [0x01, 0x64, 0x00, 0x00, 0x00, 0x03, 0x00,
           0x00, 0x00, 0xC0, 0x3F, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
           0x00, 0x00, 0x10, 0xC0, 0x00, 0x00, 0x48, 0x42, 0x11, 0x01,
           0x00, 0x00, 0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF];
var u8 = new Uint8Array(vec), items = OO.decodeFrame(u8.buffer);
eq(items.length, 3, 'frame items');
eq(items[0].seq, 100, 'seq0'); eq(items[0].v, 1.5, 'v0'); eq(items[0].flags, 0x10, 'flags0');
eq(items[1].seq, 101, 'seq1'); eq(items[1].v, -2.25, 'v1'); eq(items[1].sec, 50, 'sec1');
yes(items[2].gap, 'gap marked'); eq(items[2].v, 3, 'v2');

/* the meter's lines */
var st = OO.parseState('fn=VOLT AC;range=2;auto=1;cfg=1a2b');
eq(st.fn, 'VOLT AC', 'state fn'); eq(st.range, '2', 'state range');
var se = OO.parseSettings('backlight|I|40|40%|10/100/10;theme|E|2|amber|stock/dark/amber;version|T|0|OpenOWON-0.1.1|');
eq(se.length, 3, 'settings count');
eq(se[0].min, 10, 'int min'); eq(se[0].step, 10, 'int step');
eq(se[1].options, ['stock', 'dark', 'amber'], 'enum options');
eq(se[2].type, 'T', 'text type');

/* settings rows: the clock row carries its sync button whatever it shows */
var ck = OO.parseSettings('clock|T|0|NOT SET|')[0];
yes(OO.settingRow(ck, 'Clock').indexOf('data-sync="1"') >= 0, 'clock row: sync button when NOT SET');
ck = OO.parseSettings('clock|T|0|2026-12-08 14:05:33|')[0];
yes(OO.settingRow(ck, 'Clock').indexOf('data-sync="1"') >= 0, 'clock row: sync button when set');
yes(OO.settingRow(se[2], 'Firmware').indexOf('data-sync') < 0, 'other rows: no sync button');
yes(OO.settingRow({ name: 'x', type: 'T', text: '<b>' }, 'X').indexOf('&lt;b&gt;') >= 0, 'row text escaped');
/* B48: actions that need a yes first */
yes(/default/i.test(OO.actionConfirm('defaults')), 'defaults: asks');
yes(/off/i.test(OO.actionConfirm('power_off')), 'power off: asks');
eq(OO.actionConfirm('wifi_setup'), null, 'wifi setup: no question');

/* a reconnect's backlog: only readings newer than those held */
var its = [0, 1, 2, 3, 4].map(function (k) { return { seq: 100 + k }; });
eq(OO.freshItems(its, 102).map(function (i) { return i.seq; }), [103, 104], 'fresh: newer than held');
eq(OO.freshItems(its, 104).length, 0, 'fresh: nothing new');
eq(OO.freshItems(its, -1).length, 5, 'fresh: nothing held');
eq(OO.freshItems([{ seq: 3 }, { seq: 4 }], 500).length, 2, 'fresh: the meter restarted (all lower): a new session, kept');

/* Clear: the first reading at or after the clear */
eq(OO.keepAfter([1, 2, 3], 2), 1, 'keepAfter middle');
eq(OO.keepAfter([1, 2, 3], 9), 3, 'keepAfter none left');
eq(OO.keepAfter([1, 2, 3], 0), 0, 'keepAfter all kept');
eq(OO.keepAfter([], 5), 0, 'keepAfter empty');

/* the meter's clock: compared with this device's when the page opens */
var n = new Date(2026, 11, 8, 14, 5, 33);
eq(OO.clockPlan('0,0,0', '0,0,0', n).act, 'set', 'clock unset: set');
var cp = OO.clockPlan('2026,12,8', '14,5,34', n); eq(cp.act, 'none', 'clock 1 s: none'); eq(cp.diff, 1, 'clock 1 s ahead');
cp = OO.clockPlan('2026,12,8', '14,4,52', n); eq(cp.act, 'set', 'clock 41 s: set'); eq(cp.diff, -41, 'clock 41 s behind');
cp = OO.clockPlan('2026,12,8', '13,5,33', n); eq(cp.act, 'ask', 'clock 1 h: ask'); eq(cp.diff, -3600, 'clock 1 h behind');
eq(OO.clockPlan('2026,12,8', '14,10,33', n).act, 'set', 'clock 300 s: still set');
eq(OO.clockPlan('2026,12,8', '14,10,34', n).act, 'ask', 'clock 301 s: ask');
eq(OO.clockPlan('2026,12,7', '14,5,33', n).act, 'ask', 'clock a day out: ask');
eq(OO.clockPlan(null, '14,5,33', n).act, 'error', 'clock: no date reply');
eq(OO.clockPlan('x', '14,5,33', n).act, 'error', 'clock: bad date reply');
eq(OO.clockPlan('0,0,0', '14,5,33', n).act, 'error', 'clock: a time without a date');
eq(OO.clockPlan('2026,12,9', '0,0,0', new Date(2026, 11, 9, 0, 0, 30)).act, 'set', 'clock: midnight is a time (30 s behind)');
eq(OO.clockPlan('2026,12,8', '14,5', n).act, 'error', 'clock: short reply');
eq(OO.clockCmds(n), ['SYST:TIME 14,5,33', 'SYST:DATE 2026,12,8'], 'clock commands: time first (the meter keeps the other half; its own midnight between them)');
eq(OO.clockSafe(new Date(2026, 11, 8, 23, 59, 57)), false, 'not just before midnight');
eq(OO.clockSafe(new Date(2026, 11, 8, 23, 59, 56)), true, '4 s before midnight is fine');
eq(OO.clockSafe(n), true, 'afternoon is fine');
eq(OO.clockDelay(new Date(2026, 11, 8, 14, 5, 33, 250)), 750, 'set on the next whole second');
eq(OO.clockDelay(new Date(2026, 11, 8, 14, 5, 33, 0)), 0, 'already on a whole second');
eq(OO.clockDiffText(-41), '41 s behind', 'diff text s');
eq(OO.clockDiffText(3600), '1 h 0 min ahead', 'diff text h');
eq(OO.clockDiffText(-330), '5 min 30 s behind', 'diff text min');
eq(OO.clockDiffText(-90000), '1 day 1 h behind', 'diff text day');

eq(OO.clockAction({ act: 'set', diff: 0 }), { sync: true, toast: 'Meter clock set from this device', ask: '' }, 'action: unset');
eq(OO.clockAction({ act: 'set', diff: -41 }), { sync: true, toast: 'Meter clock corrected by 41 s', ask: '' }, 'action: drift');
eq(OO.clockAction({ act: 'ask', diff: -3600 }), { sync: false, toast: '', ask: 'The meter\'s clock is 1 h 0 min behind this device.' }, 'action: ask');
eq(OO.clockAction({ act: 'none', diff: 1 }), { sync: false, toast: '', ask: '' }, 'action: none');
eq(OO.clockAction({ act: 'error', diff: 0 }), { sync: false, toast: '', ask: '' }, 'action: error');
/* the clock row after a sync: the read-back in the meter's list format (#37) */
eq(OO.clockText('2026,12,10', '9,5,7'), '2026-12-10 09:05', 'clock row: padded like the meter');
eq(OO.clockText('0,0,0', '0,0,0'), 'NOT SET', 'clock row: unset');
eq(OO.clockText(null, '9,5,7'), null, 'clock row: no reply, leave the row');
eq(OO.clockText('2026,12,10', 'x'), null, 'clock row: bad reply, leave the row');

/* node names: the same rules as esp32/lib/wsetup */
['bench-meter', 'a', 'openowon-a3f2', 'abcdefghijklmnopqrstuvwx'].forEach(function (n) { yes(OO.nodeNameOk(n), 'name ok: ' + n); });
['', '-bench', 'bench-', 'Bench', 'bench meter', 'bench.local', 'abcdefghijklmnopqrstuvwxy'].forEach(function (n) { yes(!OO.nodeNameOk(n), 'name refused: ' + n); });

/* what shows where: the ESP32 sends no caps (everything shows); the desktop
 * live view sends caps without Wi-Fi or installs */
yes(OO.needsMet('wifi', undefined) && OO.needsMet('install', null), 'no caps: everything shows');
yes(!OO.needsMet('!install', undefined), 'no caps: the desktop note hides');
var desk = { wifi: false, install: false };
yes(!OO.needsMet('wifi', desk) && !OO.needsMet('install', desk), 'desktop: Wi-Fi and installs hide');
yes(OO.needsMet('!install', desk), 'desktop: its note shows');
yes(OO.needsMet('wifi', { wifi: true }), 'a cap that is there');

/* the Link's NTP zone from this device (issue #20): synthetic zones, as
 * off(ms) = minutes east; the strings are checked by test_link_ntp too */
var U = function (y, mo, d, h) { return Date.UTC(y, mo - 1, d, h || 0); };
var between = function (a, b, inside, outside) { return function (ms) { return ms >= a && ms < b ? inside : outside; }; };
eq(OO.posixTZ(2026, between(U(2026, 3, 8, 7), U(2026, 11, 1, 6), -240, -300), 0), '<-05>5<-04>,M3.2.0,M11.1.0', 'zone: US Eastern');
eq(OO.posixTZ(2026, between(U(2026, 3, 29, 1), U(2026, 10, 25, 1), 120, 60), 0), '<+01>-1<+02>,M3.5.0,M10.5.0/3', 'zone: central Europe');
eq(OO.posixTZ(2026, between(U(2026, 4, 4, 16), U(2026, 10, 3, 16), 600, 660), 0), '<+10>-10<+11>,M10.1.0,M4.1.0/3', 'zone: Sydney (summer at new year)');
eq(OO.posixTZ(2026, between(U(2026, 3, 8, 5) + 30 * 60e3, U(2026, 11, 1, 4) + 30 * 60e3, -150, -210), 0), '<-0330>3:30<-0230>,M3.2.0,M11.1.0', 'zone: Newfoundland (half-hour change)');
eq(OO.posixTZ(2026, function () { return 330; }, 0), '<+0530>-5:30', 'zone: India, no daylight saving');
eq(OO.posixTZ(2026, function () { return 0; }, 0), '<+00>0', 'zone: UTC');
var odd = function (ms) { return ms < U(2026, 3, 1) || (ms >= U(2026, 4, 1) && ms < U(2026, 5, 1)) ? 60 : 0; };
eq(OO.posixTZ(2026, odd, U(2026, 6, 1)), '<+00>0', 'zone changing other than twice a year: its offset now');
/* the NTP group's status line */
yes(/^Off/.test(OO.ntpText({ on: false })), 'ntp: off');
yes(/network/.test(OO.ntpText({ on: true, running: false, sync_s: -1, set_s: -1 })), 'ntp: no network');
yes(/pool\.ntp\.org/.test(OO.ntpText({ on: true, running: true, server: 'pool.ntp.org', sync_s: -1, set_s: -1 })), 'ntp: waiting for the server');
eq(OO.ntpText({ on: true, running: true, server: 'x', sync_s: 120, set_s: 30, time: '2026-12-10 14:03:22' }),
   'Synced 2 min ago; meter set 30 s ago. Time in this zone: 2026-12-10 14:03:22', 'ntp: synced and set');
yes(/OpenOWON/.test(OO.ntpText({ on: true, running: true, server: 'x', sync_s: 5, set_s: -1, time: 't' })), 'ntp: synced, meter not set');

/* the zone by place (issue #35): each entry is what "This device's" works
 * out in that place (OO.posixTZ, with this Mac's own zone data via Intl),
 * so a device there finds it; test_link_ntp checks the strings in libc */
var places = ['Pacific/Honolulu', 'America/Los_Angeles', 'America/Phoenix', 'America/Denver', 'America/Chicago', 'America/New_York',
              'America/Sao_Paulo', 'Etc/UTC', 'Europe/London', 'Europe/Paris', 'Europe/Athens', 'Europe/Moscow', 'Asia/Dubai',
              'Asia/Kolkata', 'Asia/Shanghai', 'Asia/Tokyo', 'Australia/Sydney', 'Pacific/Auckland'];
eq(OO.TZ.length, places.length, 'zones: one place each');
places.forEach(function (z, i) {
  var f = new Intl.DateTimeFormat('en-US', { timeZone: z, timeZoneName: 'longOffset' }), memo = {};
  var off = function (ms) {   /* "…, GMT+05:30" -> 330 */
    if (memo[ms] == null) { var m = /GMT([-+])(\d\d):(\d\d)/.exec(f.format(new Date(ms))); memo[ms] = m ? (m[1] === '-' ? -1 : 1) * (m[2] * 60 + +m[3]) : 0; }
    return memo[ms];
  };
  var p = OO.posixTZ(2026, off, U(2026, 6, 1));
  eq(OO.TZ[i] && OO.TZ[i][1], p, 'zones: ' + z + ' as this device works it out');
  eq(OO.tzFind(p), i, 'zones: ' + z + ' -> its entry');
  eq(OO.posixTZ(2027, off, U(2027, 6, 1)), p, 'zones: ' + z + ' the same next year');
});
eq(OO.tzFind(' <+0530>-5:30 '), 13, 'zones: a stored string, spaces and all');
eq(OO.tzFind('UTC'), 7, 'zones: UTC as typed');
eq(OO.tzFind('utc0'), 7, 'zones: UTC0');
eq(OO.tzFind('UTC+1'), -1, 'zones: an offset is Other');
eq(OO.TZ[OO.tzFind('<-05>5<-04>,M3.2.0,M11.1.0')][0], 'US & Canada Eastern (New York, Toronto)', 'zones: Toronto is named (0.2.2-rc2 R10)');
eq(OO.tzFind('CET-1CEST,M3.5.0,M10.5.0/3'), -1, 'zones: a POSIX string of another form is Other');
eq(OO.tzFind(''), -1, 'zones: nothing stored');
eq(OO.tzText('<-05>5<-04>,M3.2.0,M11.1.0'), 'UTC−5, daylight saving', 'zone in words: US Eastern');
eq(OO.tzText('<+0530>-5:30'), 'UTC+5:30', 'zone in words: India');
eq(OO.tzText('<-0330>3:30<-0230>,M3.2.0,M11.1.0'), 'UTC−3:30, daylight saving', 'zone in words: Newfoundland');
eq(OO.tzText('<+00>0'), 'UTC', 'zone in words: UTC');
eq(OO.tzText('<+00>0<+01>,M3.5.0/1,M10.5.0'), 'UTC, daylight saving', 'zone in words: UK');

/* new releases (issue #40): the banner, the notes link, the ⚙ line */
var rel = function (o) { var r = { net: true, clock: true, checking: false, pending: false, checked_s: 60, error: '', latest: '0.2.3', notes: 'https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.3', newer: { link: false, meter: false } }; for (var k in o) r[k] = o[k]; return r; };
eq(OO.releaseBanner(rel({ newer: { link: true, meter: true } })), 'OpenOWON 0.2.3 is available: Link and meter', 'release: both newer');
eq(OO.releaseBanner(rel({ newer: { link: true, meter: false } })), 'OpenOWON 0.2.3 is available: Link', 'release: the Link');
eq(OO.releaseBanner(rel({ newer: { link: false, meter: true } })), 'OpenOWON 0.2.3 is available: meter', 'release: the meter');
eq(OO.releaseBanner(rel({})), '', 'release: nothing newer, no banner');
eq(OO.releaseBanner({}), '', 'release: no answer yet');
eq(OO.releaseNotes(rel({})), 'https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.3', 'release: notes link');
eq(OO.releaseNotes(rel({ notes: 'javascript:alert(1)' })), '', 'release: no script links');
eq(OO.releaseNotes(rel({ notes: 'https://x/"onmouseover="a' })), '', 'release: no quotes');
eq(OO.releaseText(rel({})), 'Checked 60 s ago: up to date (latest 0.2.3).', 'release: up to date');
eq(OO.releaseText(rel({ checked_s: 7200, newer: { link: true, meter: true } })), 'Checked 2 h ago: OpenOWON 0.2.3 is available: Link and meter.', 'release: newer');
yes(/failed: no manifest there/.test(OO.releaseText(rel({ error: 'no manifest there (404)' }))), 'release: a failure in words');
eq(OO.releaseText(rel({ checked_s: -1, latest: '' })), 'Not checked yet.', 'release: nothing until Check now (issue #51)');
eq(OO.releaseText(rel({ checked_s: -1, latest: '', net: false })), 'Not checked yet.', 'release: no network, no request: nothing to wait for');
eq(OO.releaseText(rel({ checked_s: -1, latest: '', pending: true, clock: false })), 'Setting the Link\'s clock…', 'release: Check now waits for the clock');
eq(OO.releaseText(rel({ pending: true, clock: false })), 'Setting the Link\'s clock…', 'release: and again after a result');
eq(OO.releaseText(rel({ checked_s: -1, latest: '', pending: true })), 'Checking…', 'release: asked, with a clock');
yes(/failed: couldn't set the Link's clock/.test(OO.releaseText(rel({ error: 'couldn\'t set the Link\'s clock by NTP, which HTTPS needs' }))), 'release: no clock in time, in words');
eq(OO.releaseText(rel({ checking: true })), 'Checking…', 'release: checking');

/* one-click updates (issue #41): the Link first, the meter only while it
 * runs OpenOWON; the job's progress and errors in words; the meter's warning */
eq(OO.releaseNext(rel({ newer: { link: true, meter: true } }), 'ours'), 'link', 'next: both newer, the Link first');
eq(OO.releaseNext(rel({ newer: { link: false, meter: true } }), 'ours'), 'meter', 'next: then the meter');
eq(OO.releaseNext(rel({ newer: { link: false, meter: true } }), 'stock'), '', 'next: not on stock');
eq(OO.releaseNext(rel({ newer: { link: false, meter: true } }), 'none'), '', 'next: not with the meter off');
eq(OO.releaseNext(rel({})), '', 'next: nothing newer');
eq(OO.releaseAction(rel({ newer: { link: true, meter: true } }), 'ours'), 'Update the Link to 0.2.3', 'action: the Link');
eq(OO.releaseAction(rel({ newer: { link: false, meter: true } }), 'ours'), 'Update the meter to 0.2.3', 'action: the meter');
var job = function (o) { var j = { part: 'link', state: 'fetching', version: '0.2.3', got: 0, size: 1048576, error: '' }; for (var k in o) j[k] = o[k]; return j; };
eq(OO.releaseJobText(job({ got: 524288 })), 'Downloading the Link firmware 0.2.3: 50% (512 of 1024 KB)', 'job: progress');
eq(OO.releaseJobPct(job({ got: 524288 })), 50, 'job: percent');
eq(OO.releaseJobPct(job({ state: 'restarting', got: 1048576 })), 100, 'job: done is 100%');
yes(/restarting/.test(OO.releaseJobText(job({ state: 'restarting' }))), 'job: the Link restarts');
yes(/meter firmware 0\.2\.3.*install/i.test(OO.releaseJobText(job({ part: 'meter', state: 'installing' }))), 'job: the meter installs');
eq(OO.releaseJobText(job({ part: 'meter', state: 'failed', error: 'the file\'s SHA-256 doesn\'t match the release\'s: not used' })),
   'The meter update failed: the file\'s SHA-256 doesn\'t match the release\'s: not used.', 'job: a failure in words');
eq(OO.releaseJobText(job({ state: 'idle' })), '', 'job: idle says nothing');
eq(OO.releaseJobText(undefined), '', 'job: none (an older Link)');
yes(OO.releaseJobActive(job({})) && OO.releaseJobActive(job({ state: 'restarting' })) && !OO.releaseJobActive(job({ state: 'failed' })) && !OO.releaseJobActive(undefined), 'job: active while fetching or restarting');
var warn = OO.meterUpdateWarning('0.2.3');
yes(/0\.2\.3/.test(warn), 'warning: the version');
yes(/erase/i.test(warn) && /settings/.test(warn) && /saved readings/.test(warn), 'warning: settings and saved readings are erased');
yes(/stay on|keep the meter on|switched on/i.test(warn), 'warning: the meter must stay on');
yes(/calibration/i.test(warn), 'warning: calibration is kept');

/* the Link's row (GET /api/status): the backlog said only when it's off (issue #49) */
eq(OO.linkLine({ fw: 'link-0.2.2', node: 'meter', backlog: 700 }), 'link-0.2.2 · meter.local', 'link line: a backlog');
eq(OO.linkLine({ fw: 'link-0.2.1', node: 'meter' }), 'link-0.2.1 · meter.local', 'link line: an older Link says nothing');
yes(/meter\.local · .*readings? .*not kept/i.test(OO.linkLine({ fw: 'link-0.2.2', node: 'meter', backlog: 0 })), 'link line: the backlog is off');

if (fails.length) throw new Error(fails.length + ' of ' + count + ' failed:\n' + fails.join('\n'));
'ok ' + count;
