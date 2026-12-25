#!/bin/sh
# The page under JavaScriptCore, via osascript: no Node needed.
#  1. esp32/web/js/core.js (pure: stats, scales, frames, parsing) against test/run.js
#  2. a smoke run of the whole page (app.js) on a stub DOM in demo mode
#  then its protocol, clock, releases and layout; the layout also in headless
#  Chrome when one is here (CHROME=, or Playwright's headless shell)
# Skipped where osascript doesn't exist.
cd "$(dirname "$0")/.." || exit 1
if ! command -v osascript >/dev/null 2>&1; then echo "test-web: no osascript here, skipped"; exit 0; fi
run() {   # files... -> the last expression's value, or FAIL ...
  src=$(mktemp)
  cat "$@" > "$src"
  osascript -l JavaScript -e "ObjC.import('Foundation'); var s = \$.NSString.stringWithContentsOfFileEncodingError('$src', 4, null).js; try { eval(s) } catch (e) { 'FAIL ' + e.message + ' ' + (e.line || '') }" 2>&1
  rm -f "$src"
}
out=$(run esp32/web/js/core.js esp32/web/test/run.js)
echo "test-web core: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# The theme selector: each choice has a body[data-theme=...] block setting
# every variable Bench sets, and the meter's Stock, Dark and Amber are
# there (EEVblog #345).
vars() { sed -n "/body\[data-theme=$1\] {/,/}/p" esp32/web/css/app.css | grep -o -- '--[a-z0-9]*:' | sort -u; }
want=$(vars bench); fail=
themes=$(grep 'id="theme"' esp32/web/index.html | grep -o 'data-t="[a-z]*"' | cut -d'"' -f2)
for t in $themes; do
  have=$(vars "$t"); missing=
  for v in $want; do printf '%s\n' "$have" | grep -qxF -- "$v" || missing="$missing $v"; done
  [ -n "$missing" ] && fail="$fail $t lacks$missing"
done
for t in stock dark amber; do
  case " $(echo $themes) " in *" $t "*) ;; *) fail="$fail no $t theme" ;; esac
done
[ -n "$want" ] || fail="$fail no bench variables found"
if [ -n "$fail" ]; then echo "test-web themes: FAIL$fail"; exit 1; fi
echo "test-web themes: ok $(echo $themes)"
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var n = 0;
  for (var k = 0; k < 40; k++) intervals.forEach(function (f) { f(); });
  for (var i = 0; i < 6 && frames.length; i++) { var f = frames.shift(); f(); n++; }
  var E = elements, step = function () { while (frames.length) { var f = frames.shift(); f(); n++; if (n > 60) break; } };
  /* a selection drag, hover, wheel zoom, the log axis, limits, a snapshot */
  E.main.onmousedown({ clientX: 200, clientY: 100 });
  E.main.onmousemove({ clientX: 500, clientY: 120 });
  window_mouseup = true;
  step();
  E.main.onwheel({ deltaY: -1, clientX: 400, preventDefault: function () {} });
  step();
  E.ylog._l.click({ target: { classList: { contains: function () { return false; } } } });
  E['lim-lo'].value = '1000'; E['lim-hi'].value = '200000'; E['lim-lo'].onchange();
  E.snap.onclick();
  E.gauss.onclick.call(E.gauss);
  E.hlog._l.click({ target: {} });
  E.xmode._l.click({ target: {} });
  E.rec.onclick.call(E.rec); for (var k = 0; k < 20; k++) intervals.forEach(function (f) { f(); }); E.rec.onclick.call(E.rec);
  E.main.ondblclick();
  E.banner._l.click({ target: { dataset: { clk: 'leave' } } });   /* the clock question's buttons */
  E.banner._l.click({ target: { dataset: { clk: 'sync' } } });
  E.settings._l.click({ target: { classList: { contains: function () { return false; } }, parentElement: null, dataset: { sync: '1' } } });
  E['ntp-here'].onclick();                          /* NTP: this device's zone, on, save */
  var zv = function () { return E['ntp-zone'].value || E['ntp-tz'].value; };
  if (!/^<[-+]\d+>/.test(zv())) return 'FAIL this device\'s zone: ' + zv();
  E['ntp-zone'].value = ''; E['ntp-tz'].value = ''; E['ntp-on'].onclick.call(E['ntp-on']);
  if (!zv()) return 'FAIL turning NTP on with no zone fills this device\'s';
  E['ntp-save'].onclick();
  E.clear.onclick(); step();                        /* Clear, then live readings again */
  for (var k = 0; k < 20; k++) intervals.forEach(function (f) { f(); }); step();
  E.ov.onmousedown({ clientX: 300 }); E.ov.onmousemove({ clientX: 350 });
  step();
  timers.forEach(function (t) { t(); });
  return 'ok frames=' + n;
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web smoke: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 3. the page against a stand-in C3 (esp32/web/test/proto.js): what it asks
#    for on connect, and the clock check end to end.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [];
  function want(c, what) { if (!c) fail.push(what); }
  sock.onopen();
  want(sent.length && sent[0].t === 'hello', 'asks for hello on connect (the C3 sends nothing at the handshake)');
  c3({ t: 'hello', fw: 'link-test', node: 'm', meter: 'ours', idn: 'OWON,XDM1241,0,OpenOWON-test' });
  c3({ t: 'settings', raw: 'clock|T|0|NOT SET|;battery|T|0|4.0 V  80%|' });
  var d = lastCmd('SYST:DATE?');
  want(d, 'asks the meter for its date once the settings show a clock');
  if (d) c3({ t: 'reply', id: d.id, line: '0,0,0', timeout: false });
  var t = lastCmd('SYST:TIME?');
  want(t, 'then its time');
  if (t) c3({ t: 'reply', id: t.id, line: '0,0,0', timeout: false });
  timers.splice(0).forEach(function (f) { f(); });   /* the wait for the next whole second */
  var sets = sentCmds().filter(function (c) { return /^SYST:(DATE|TIME) \d/.test(c); });
  want(sets.length === 2, 'an unset clock is set: ' + JSON.stringify(sets));
  var now = new Date();
  want(sets[1] === 'SYST:DATE ' + now.getFullYear() + ',' + (now.getMonth() + 1) + ',' + now.getDate(), 'date from this device');
  var asks = function () { return sentCmds().filter(function (c) { return c === 'SYST:DATE?'; }).length; };
  want(asks() === 2, 'reads the clock back after setting it');
  var n = sent.length, a = asks();
  c3({ t: 'settings', raw: 'clock|T|0|2026-12-08 14:05|' });
  want(asks() === a && sent.length === n, 'checked once per page load');
  /* readings: a backlog, live ones, then reconnects (a phone waking) */
  c3frames(0, 100); flush(); c3frames(100, 20);
  want(render() === '120', 'backlog + live: ' + render());
  sock.onopen(); c3frames(0, 130); flush();
  want(render() === '130', 'a reconnect adds only the new readings, got ' + render());
  elements.clear.onclick();
  sock.onopen(); c3frames(0, 140); flush();
  want(render() === '10', 'Clear survives a reconnect: only readings after it, got ' + render());
  /* SPEED (issue #70): VLO and ULO by the setting, S / M / F by stock's RATE */
  var spd = function (r) { elements.speed._l.click({ target: { dataset: { r: r } } }); return sent[sent.length - 1]; };
  var m = spd('V');
  want(m.t === 'set' && m.name === 'speed' && m.value === 3, 'V sets speed 3 (VLO): ' + JSON.stringify(m));
  m = spd('U');
  want(m.t === 'set' && m.name === 'speed' && m.value === 4, 'U sets speed 4 (ULO): ' + JSON.stringify(m));
  m = spd('M');
  want(m.t === 'cmd' && m.scpi === 'RATE M', 'M is RATE M: ' + JSON.stringify(m));
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok ' + sent.length + ' sent';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web protocol: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 4. a fresh page whose meter clock is far out: it asks, and the question
#    stays through a reconnect's hello until answered.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [];
  function want(c, what) { if (!c) fail.push(what); }
  sock.onopen();
  c3({ t: 'hello', fw: 'link-test', node: 'm', meter: 'ours', idn: 'x' });
  c3({ t: 'settings', raw: 'clock|T|0|2026-01-01 00:00|' });
  c3({ t: 'reply', id: lastCmd('SYST:DATE?').id, line: '2026,1,1', timeout: false });
  c3({ t: 'reply', id: lastCmd('SYST:TIME?').id, line: '0,0,0', timeout: false });
  timers.splice(0).forEach(function (f) { f(); });
  var sets = function () { return sentCmds().filter(function (c) { return /^SYST:(DATE|TIME) \d/.test(c); }); };
  want(sets().length === 0, 'far out: nothing set without asking');
  want(/Sync/.test(elements.banner.innerHTML), 'far out: asks');
  sock.onopen(); c3({ t: 'hello', fw: 'link-test', node: 'm', meter: 'ours', idn: 'x', usb_busy: false });
  want(/Sync/.test(elements.banner.innerHTML) && elements.banner.classList.contains('on'), 'the question survives a reconnect');
  elements.banner._l.click({ target: { dataset: { clk: 'sync' } } });
  timers.splice(0).forEach(function (f) { f(); });
  want(sets().length === 2, 'Sync sets it: ' + JSON.stringify(sets()));
  want(!elements.banner.classList.contains('on'), 'and the question goes');
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web clock question: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 5. the Link keeps the meter's clock by NTP (issue #20): the page leaves it
#    be on opening, far out or not; its Sync button still sets it.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [];
  function want(c, what) { if (!c) fail.push(what); }
  sock.onopen();
  c3({ t: 'hello', fw: 'link-test', node: 'm', meter: 'ours', idn: 'x', ntp: true });
  c3({ t: 'settings', raw: 'clock|T|0|2026-01-01 00:00|' });
  want(!lastCmd('SYST:DATE?') && !lastCmd('SYST:TIME?'), 'NTP keeps the clock: the page asks nothing');
  want(!/Sync/.test(elements.banner.innerHTML), 'and asks no question');
  elements.settings._l.click({ target: { classList: { contains: function () { return false; } }, parentElement: null, dataset: { sync: '1' } } });
  timers.splice(0).forEach(function (f) { f(); });
  want(sentCmds().filter(function (c) { return /^SYST:(DATE|TIME) \d/.test(c); }).length === 2, 'Sync still sets it');
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web NTP keeps the clock: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 6. NTP status while ⚙ is open (issue #33, 0.2.2-rc2 R10): Asking is read
#    again every few seconds until it syncs, is turned off or ⚙ closes.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [], ntp, asked = 0;
  function want(c, what) { if (!c) fail.push(what); }
  function now(v) { return { then: function (f) { return now(f(v)); }, catch: function () { return this; } }; }
  fetch = function (path) {   /* the Link's answers, at once */
    if (path === '/api/ntp') asked++;
    return now({ json: function () { return path === '/api/ntp' ? ntp : { caps: { wifi: true }, fw: 'link-test', node: 'm' }; } });
  };
  function asking() { ntp = { on: 1, running: 1, sync_s: -1, set_s: -1, server: 'pool.ntp.org', tz: 'UTC0', time: '' }; }
  function tick() { timers.splice(0).forEach(function (f) { f(); }); }
  var msg = function () { return elements['ntp-msg'].textContent; };
  timers.splice(0);
  asking(); elements.gear.onclick();
  want(/^Asking/.test(msg()), 'opening ⚙ shows Asking: ' + msg());
  var n = asked; tick();
  want(asked === n + 1 && /^Asking/.test(msg()), 'still asking: read again');
  ntp = { on: 1, running: 1, sync_s: 3, set_s: 2, server: 'pool.ntp.org', tz: 'UTC0', time: '12:00' };
  tick();
  want(/^Synced 3 s ago; meter set 2 s ago/.test(msg()), 'synced without reopening: ' + msg());
  n = asked; tick();
  want(asked === n, 'synced: no more reads');
  asking(); elements.gear.onclick(); ntp.on = 0; tick();
  want(/^Off/.test(msg()), 'turned off: ' + msg());
  n = asked; tick();
  want(asked === n, 'off: no more reads');
  asking(); elements.gear.onclick(); elements.close.onclick();
  n = asked; tick();
  want(asked === n, '⚙ closed: no more reads');
  ntp.on = 0; elements.gear.onclick();
  n = asked; tick();
  want(asked === n, 'NTP off: no polling');
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web NTP status refresh: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 7. the NTP zone by place (issue #35) against a stand-in /api/ntp: the
#    stored zone shown as its entry or as Other, a pick kept through a
#    refresh, what Save sends, this device's.
pre=$(mktemp)
cat > "$pre" <<'JS'
var ntp = { on: false, tz: '<+00>0<+01>,M3.5.0/1,M10.5.0', server: 'pool.ntp.org', running: false, sync_s: -1, set_s: -1 }, posts = [];
function now(v) { return { then: function (f) { return now(f(v)); }, catch: function () { return this; } }; }   /* a promise, but at once */
fetch = function (path, o) {
  if (o && o.body) posts.push(JSON.parse(o.body));
  var r = path === '/api/status' ? { fw: 'x', node: 'm', caps: { wifi: true } } : path === '/api/ntp' ? (o.body ? { ok: true } : ntp) : {};
  return now({ json: function () { return r; } });
};
JS
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [], E = elements;
  function want(c, what) { if (!c) fail.push(what); }
  var save = function () { E['ntp-save'].onclick(); return posts[posts.length - 1].tz; };
  var refresh = function () { timers.splice(0).forEach(function (f) { f(); }); };
  want(E['ntp-zone'].value === OO.TZ[8][1] && E['ntp-tz'].hidden, 'a stored zone in the list shows as its entry');
  want(/>UK \(London\)</.test(E['ntp-zone'].innerHTML) && /&lt;-05&gt;5&lt;-04&gt;,M3.2.0,M11.1.0/.test(E['ntp-zone'].innerHTML), 'the list: names, strings escaped');
  ntp.tz = 'UTC+1'; save(); refresh();
  want(E['ntp-zone'].value === '' && !E['ntp-tz'].hidden && E['ntp-tz'].value === 'UTC+1' && E['ntp-other'].textContent === 'Other…', 'any other: Other, with the string');
  E['ntp-zone'].value = OO.TZ[5][1]; E['ntp-zone'].onchange.call(E['ntp-zone']);
  want(E['ntp-tz'].hidden, 'picking an entry hides the box');
  var t = save();
  want(t === '<-05>5<-04>,M3.2.0,M11.1.0', 'Save sends the entry\'s string: ' + t);
  refresh();
  want(E['ntp-zone'].value === OO.TZ[5][1], 'a refresh with the zone unchanged keeps the pick');
  E['ntp-zone'].value = ''; E['ntp-zone'].onchange.call(E['ntp-zone']); E['ntp-tz'].value = ' UTC+1 ';
  want(!E['ntp-tz'].hidden && save() === 'UTC+1', 'Other: the box, as typed');
  E['ntp-here'].onclick();
  var z = E['ntp-zone'].value || E['ntp-tz'].value;
  want(/^<[-+]\d+>/.test(z) && (E['ntp-zone'].value || /^This device's: UTC/.test(E['ntp-other'].textContent)), 'this device\'s: ' + z);
  ntp.tz = ''; refresh(); save(); refresh();
  want(E['ntp-zone'].value || /^This device's/.test(E['ntp-other'].textContent), 'none stored: this device\'s');
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok ' + posts.length + ' saved';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js "$pre" esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$pre" "$drive"
echo "test-web NTP zone by place: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 8. Sync from the ⚙ panel (#37): the C3 re-sends the settings list only
#    when cfg changes, and setting the clock doesn't change it, so the page
#    reads the clock back and the row shows what the meter now holds.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [];
  function want(c, what) { if (!c) fail.push(what); }
  sock.onopen();
  c3({ t: 'hello', fw: 'link-test', node: 'm', meter: 'ours', idn: 'x' });
  var now = new Date();                              /* the meter in step: nothing to do on load */
  c3({ t: 'settings', raw: 'clock|T|0|2001-02-03 04:05|;battery|T|0|4.0 V  80%|' });
  c3({ t: 'reply', id: lastCmd('SYST:DATE?').id, line: now.getFullYear() + ',' + (now.getMonth() + 1) + ',' + now.getDate(), timeout: false });
  c3({ t: 'reply', id: lastCmd('SYST:TIME?').id, line: now.getHours() + ',' + now.getMinutes() + ',' + now.getSeconds(), timeout: false });
  timers.splice(0).forEach(function (f) { f(); });
  var row = function () { return elements.settings.innerHTML; };
  want(/2001-02-03 04:05/.test(row()), 'the row starts from the list: ' + row());
  var d0 = lastCmd('SYST:DATE?');
  elements.settings._l.click({ target: { classList: { contains: function () { return false; } }, parentElement: null, dataset: { sync: '1' } } });
  timers.splice(0).forEach(function (f) { f(); });   /* the wait for the next whole second */
  var cs = sentCmds();
  want(/^SYST:TIME \d/.test(cs[cs.length - 3]) && /^SYST:DATE \d/.test(cs[cs.length - 2]) && cs[cs.length - 1] === 'SYST:DATE?',
       'Sync sets the clock, then reads it back: ' + JSON.stringify(cs.slice(-3)));
  var d = lastCmd('SYST:DATE?');
  if (d && d !== d0) c3({ t: 'reply', id: d.id, line: '2026,12,10', timeout: false });
  var t = lastCmd('SYST:TIME?');
  want(t && sent.indexOf(t) > sent.indexOf(d), 'then its time');
  if (t) c3({ t: 'reply', id: t.id, line: '9,5,7', timeout: false });
  want(/2026-12-10 09:05/.test(row()) && !/2001-02-03/.test(row()), 'the row shows what the meter holds: ' + row());
  want(/data-sync="1"/.test(row()), 'and keeps its Sync button');
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web clock sync: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 9. new releases (issue #40) against a stand-in /api/release: the banner
#    shows when something is newer, not when equal; Check now and the
#    manifest URL post; Update… opens ⚙. Only Check now asks (issue #51):
#    no switch, and "Not checked yet" with no result.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [], calls = [], thrown = [];
  function want(c, what) { if (!c) fail.push(what); }
  /* fetch answering at once, as the C3 would */
  function now(v) { return { then: function (f) { try { var r = f(v); return r && r.then ? r : now(r); } catch (e) { thrown.push(e.message); return now(); } }, catch: function () { return this; } }; }
  var release = {};
  fetch = function (path, o) {
    var post = !!(o && o.method === 'POST');
    calls.push({ path: path, post: post, body: post ? JSON.parse(o.body) : null });
    var d = path === '/api/status' ? { fw: 'link-0.2.1+abc', node: 'm', meter: 'ours', idn: 'OWON,XDM1241,0,OpenOWON-0.2.1', wayback: true }
          : path === '/api/release' ? (post ? { ok: true } : release) : path === '/api/ntp' ? { on: false } : { ok: true };
    return now({ json: function () { return d; } });
  };
  var base = { url: '', net: true, clock: true, checking: false, pending: false, checked_s: 30, error: '',
               latest: '0.2.3', tag: 'v0.2.3', notes: 'https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.3',
               files: { meter: true, link: true }, link_ver: 'link-0.2.1', meter_ver: 'OpenOWON-0.2.1' };
  function rel(newer) { var r = JSON.parse(JSON.stringify(base)); r.newer = newer; return r; }
  var bar = elements.relbar || el('relbar');
  release = rel({ link: false, meter: false }); release.checked_s = -1; release.latest = ''; release.tag = ''; release.notes = '';
  elements.gear.onclick();
  want(elements['rel-st'].textContent === 'Not checked yet.', 'after a restart: Not checked yet: ' + elements['rel-st'].textContent);
  want(!bar.classList.contains('on'), 'and no banner');
  want(!calls.some(function (c) { return c.path === '/api/release' && c.post; }), 'opening ⚙ asks for no check');
  release = rel({ link: true, meter: true });
  elements.gear.onclick();
  want(calls.some(function (c) { return c.path === '/api/release' && !c.post; }), 'opening ⚙ asks /api/release');
  want(bar.classList.contains('on'), 'newer: the banner shows');
  want(/OpenOWON 0\.2\.3 is available: Link and meter/.test(bar.innerHTML), 'the banner says what: ' + bar.innerHTML);
  want(/What's new/.test(bar.innerHTML) && /releases\/tag\/v0\.2\.3/.test(bar.innerHTML), 'and links the notes');
  want(/data-rel="link"[^>]*>Update the Link to 0\.2\.3</.test(bar.innerHTML), 'and offers the Link\'s update first (issue #41)');
  bar._l.click({ target: { dataset: { rel: 'update' } } });
  want(elements.body.classList.contains('open'), 'Update… opens ⚙');
  release = rel({ link: false, meter: false });
  elements.gear.onclick();
  want(!bar.classList.contains('on'), 'equal: no banner');
  want(/up to date/.test(elements['rel-st'].textContent), 'equal: ⚙ says up to date: ' + elements['rel-st'].textContent);
  calls.length = 0;
  elements['rel-now'].onclick();
  want(calls.some(function (c) { return c.path === '/api/release' && c.post && c.body.check === 1; }), 'Check now posts {check:1}');
  release = rel({ link: false, meter: false }); release.pending = true; release.clock = false;
  timers.splice(0).forEach(function (f) { f(); });
  want(elements['rel-st'].textContent === 'Setting the Link\'s clock…', 'Check now waits for the clock: ' + elements['rel-st'].textContent);
  want(timers.length === 1, 'and asks again shortly');
  release = rel({ link: true, meter: false }); release.checking = true; release.pending = true;
  timers.splice(0).forEach(function (f) { f(); });
  want(elements['rel-st'].textContent === 'Checking…', 'while it checks, ⚙ says so');
  want(timers.length === 1, 'and asks again shortly');
  release.checking = false; release.pending = false;
  timers.splice(0).forEach(function (f) { f(); });
  want(/available: Link · /.test(bar.innerHTML), 'the result lands: ' + bar.innerHTML);
  want(timers.length === 0, 'and the asking stops');
  calls.length = 0;
  elements['rel-url'].value = ' http://192.168.1.20:8000/openowon-release.json ';
  elements['rel-save'].onclick();
  want(calls.some(function (c) { return c.post && c.body.url === 'http://192.168.1.20:8000/openowon-release.json'; }), 'the manifest URL posts, trimmed');
  want(!calls.some(function (c) { return c.post && c.body.check; }), 'and asks for no check: that is Check now\'s');
  want(!thrown.length, 'nothing threw: ' + thrown.join('; '));
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web releases: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# no on/off switch any more (issue #51): only Check now asks
if grep -q 'rel-on' esp32/web/index.html esp32/web/js/app.js; then echo "test-web releases: FAIL the old on/off switch is back"; exit 1; fi
# 10. one-click updates (issue #41) against a stand-in /api/release: the Link
#    first and in one click, its progress, the restart and the new version;
#    the meter only after the warning, only while it runs OpenOWON; refusals
#    and failures in words.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [], calls = [], thrown = [], asked = [], answer = true;
  function want(c, what) { if (!c) fail.push(what); }
  function now(v) { return { then: function (f) { try { var r = f(v); return r && r.then ? r : now(r); } catch (e) { thrown.push(e.message); return now(); } }, catch: function () { return this; } }; }
  var release = {}, postAnswer = { ok: true }, fw = 'link-0.2.1+abc';
  fetch = function (path, o) {
    var post = !!(o && o.method === 'POST');
    calls.push({ path: path, post: post, body: post ? JSON.parse(o.body) : null });
    var d = path === '/api/status' ? { fw: fw, node: 'm', meter: 'ours', idn: 'OWON,XDM1241,0,OpenOWON-0.2.1', wayback: true }
          : path === '/api/release' ? (post ? postAnswer : release) : path === '/api/ntp' ? { on: false } : { ok: true };
    return now({ json: function () { return d; } });
  };
  confirm = function (q) { asked.push(q); return answer; };
  function rel(newer, job) {
    return { on: true, url: '', net: true, clock: true, checking: false, pending: false, checked_s: 30, error: '', latest: '0.2.3', tag: 'v0.2.3',
             notes: '', files: { meter: true, link: true }, newer: newer, link_ver: 'link-0.2.1', meter_ver: 'OpenOWON-0.2.1',
             job: job || { part: 'meter', state: 'idle', version: '', got: 0, size: 0, error: '' } };
  }
  function installs() { return calls.filter(function (c) { return c.post && c.body && c.body.install; }); }
  var bar = elements.relbar || el('relbar'), E = elements;
  sock.onopen();
  c3({ t: 'hello', fw: 'link-0.2.1+abc', node: 'm', meter: 'ours', idn: 'OWON,XDM1241,0,OpenOWON-0.2.1' });

  /* the Link: offered first, one click, no question */
  release = rel({ link: true, meter: true });
  E.gear.onclick();
  want(/data-rel="link"/.test(bar.innerHTML) && !/data-rel="meter"/.test(bar.innerHTML), 'both newer: only the Link is offered: ' + bar.innerHTML);
  want(E['rel-act'].textContent === 'Update the Link to 0.2.3' && !E['rel-actrow'].hidden, '⚙ offers the same');
  bar._l.click({ target: { dataset: { rel: 'link' } } });
  want(!asked.length, 'the Link: one click, no question');
  want(installs().length === 1 && installs()[0].body.install === 'link' && installs()[0].body.confirm === 'INSTALL', 'posts {install:link, confirm:INSTALL}');
  release = rel({ link: true, meter: true }, { part: 'link', state: 'fetching', version: '0.2.3', got: 655360, size: 1310720, error: '' });
  timers.splice(0).forEach(function (f) { f(); });
  want(/Downloading the Link firmware 0\.2\.3: 50% \(640 of 1280 KB\)/.test(bar.innerHTML), 'progress in the banner: ' + bar.innerHTML);
  want(/50%/.test(E['rel-job'].textContent) && !E['rel-prog'].hidden && E['rel-bar'].style.width === '50%', 'and in ⚙, with a bar');
  want(E['rel-actrow'].hidden, 'no second click while it runs');
  want(timers.length >= 1, 'it keeps asking while it downloads');
  release.job.state = 'restarting'; release.job.got = 1310720;
  timers.splice(0).forEach(function (f) { f(); });
  want(/restarting/.test(bar.innerHTML), 'then says the Link restarts: ' + bar.innerHTML);
  sock.onopen(); fw = 'link-0.2.3+def';
  c3({ t: 'hello', fw: 'link-0.2.3+def', node: 'm', meter: 'ours', idn: 'OWON,XDM1241,0,OpenOWON-0.2.1' });
  want(/link-0\.2\.3/.test(E['fw-link'].textContent), 'the new version shows: ' + E['fw-link'].textContent);
  want(/now runs link-0\.2\.3/.test(E.toast.textContent), 'and says so: ' + E.toast.textContent);

  /* the meter: next, only after the warning */
  timers.splice(0);
  release = rel({ link: false, meter: true });
  calls.length = 0;
  E.gear.onclick();
  want(/data-rel="meter"[^>]*>Update the meter to 0\.2\.3</.test(bar.innerHTML), 'then the meter is offered: ' + bar.innerHTML);
  answer = false;
  bar._l.click({ target: { dataset: { rel: 'meter' } } });
  want(asked.length === 1, 'the meter asks first');
  var q = asked[0] || '';
  want(/erase/.test(q) && /settings/.test(q) && /saved readings/.test(q), 'the warning says what is erased: ' + q);
  want(/switched on/.test(q), 'and that the meter stays on');
  want(!installs().length, 'Cancel: nothing posted');
  answer = true;
  E['rel-act'].onclick.call(E['rel-act']);
  want(asked.length === 2 && installs().length === 1 && installs()[0].body.install === 'meter', 'OK: posts {install:meter}');
  release = rel({ link: false, meter: true }, { part: 'meter', state: 'fetching', version: '0.2.3', got: 92160, size: 184320, error: '' });
  timers.splice(0).forEach(function (f) { f(); });
  want(/Downloading the meter firmware 0\.2\.3: 50%/.test(bar.innerHTML), 'meter progress: ' + bar.innerHTML);
  release.job.state = 'failed'; release.job.error = 'the file\'s SHA-256 doesn\'t match the release\'s: not used';
  timers.splice(0).forEach(function (f) { f(); });
  want(/The meter update failed: the file's SHA-256 doesn't match/.test(bar.innerHTML.replace(/&#39;/g, '\'')), 'a failure in words: ' + bar.innerHTML);
  want(E['rel-job'].classList.contains('bad'), 'marked as a failure in ⚙');
  want(timers.length === 0, 'and the asking stops');

  /* a refusal, in words */
  postAnswer = { ok: false, why: 'first load the way back (stock V4.9.1): Firmware, Choose a firmware file' };
  release = rel({ link: false, meter: true });
  E.gear.onclick();
  bar._l.click({ target: { dataset: { rel: 'meter' } } });
  want(/Not started: first load the way back/.test(E['rel-job'].textContent) && E['rel-job'].classList.contains('bad'), 'a refusal in ⚙: ' + E['rel-job'].textContent);
  want(/Not started/.test(E.toast.textContent), 'and as a toast');

  /* stock on the meter: nothing to click for it */
  c3({ t: 'hello', fw: 'link-0.2.3+def', node: 'm', meter: 'stock', idn: 'OWON,XDM1241,0,V4.9.1' });
  calls.length = 0;
  E.gear.onclick();
  want(!/data-rel="meter"/.test(bar.innerHTML) && E['rel-actrow'].hidden, 'stock: no meter button: ' + bar.innerHTML);
  want(!installs().length, 'and nothing posted');
  want(!thrown.length, 'nothing threw: ' + thrown.join('; '));
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web one-click updates: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 11. the Update panel: a chosen Link update shows a short card (#47)
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [];
  function want(c, what) { if (!c) fail.push(what); }
  /* an ESP32 app image (fwKind's "link"), chosen in the file picker */
  var b = new Uint8Array(1288192), head = [0xe9, 6, 2, 0x2f], tag = 'link-0.2.2-rc4', i;
  for (i = 0; i < 4; i++) b[i] = head[i];
  b[32] = 0x32; b[33] = 0x54; b[34] = 0xcd; b[35] = 0xab;
  for (i = 0; i < tag.length; i++) b[1000 + i] = tag.charCodeAt(i);
  var name = 'OpenOWON-Link-0.2.2-rc4-c3-update.bin';
  var f = { name: name, arrayBuffer: function () { return { then: function (k) { k(b.buffer); } }; } };
  var picker = elements['fw-file'];
  picker.files = [f];
  picker.onchange.call(picker);
  var what = elements['fw-what'].textContent, note = elements['fw-note'].textContent;
  want(what === 'Link firmware 0.2.2-rc4 · 1258 KB', 'what: ' + what);
  want(note.indexOf('The other way') < 0 && note.length < 90, 'a line: ' + note);
  want(note.indexOf(name) < 0, 'no file name: ' + note);
  want(!elements['fw-card'].hidden, 'the card shows');
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web update card: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 11b. the way back (issue #75) against a stand-in /api/status: OpenOWON over
#    OpenOWON installs with no way back kept; from stock or an unknown meter
#    the page asks for the way back first, and stock can't be put back
#    without it. Where none is kept, the page says where V4.9.1 is.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [], calls = [], thrown = [], status = {};
  function want(c, what) { if (!c) fail.push(what); }
  function now(v) { return { then: function (f) { try { var r = f(v); return r && r.then ? r : now(r); } catch (e) { thrown.push(e.message); return now(); } }, catch: function () { return this; } }; }
  fetch = function (path, o) {
    var post = !!(o && o.method === 'POST');
    calls.push({ path: path, post: post, body: post && typeof o.body === 'string' ? JSON.parse(o.body) : null });
    var d = path === '/api/status' ? status : path === '/api/release' ? {} : path === '/api/ntp' ? { on: false } : { ok: true };
    return now({ json: function () { return d; } });
  };
  confirm = function () { return true; };
  var E = elements;
  function image(stock) {             /* a meter image fwKind knows: SP, reset, and the version string */
    var b = new Uint8Array(200000), w = [0x00, 0x63, 0x00, 0x20, 0xad, 0x2a, 0x00, 0x08], tag = 'OpenOWON-0.2.3', i;
    for (i = 0; i < 8; i++) b[i] = w[i];
    if (!stock) for (i = 0; i < tag.length; i++) b[5000 + i] = tag.charCodeAt(i);
    return b;
  }
  function pick(stock) {
    var b = image(stock), f = { name: 'x.bin', arrayBuffer: function () { return { then: function (k) { k(b.buffer); } }; } };
    E['fw-file'].files = [f];
    E['fw-file'].onchange.call(E['fw-file']);
    var c = E['fw-acts'].children;
    return c.length ? c[c.length - 1] : null;
  }
  function at(meter, wayback) {
    status = { fw: 'link-0.2.3+abc', node: 'm', meter: meter, idn: 'x', wayback: wayback };
    E.gear.onclick();
  }
  var where = function () { return !E['wb-where'].hidden; };
  at('ours', false);
  var b = pick(false);
  want(b && b.textContent === 'Install on the meter', 'ours, no way back: Install: ' + (b && b.textContent));
  want(E['fw-wire-row'].hidden, 'ours: no reset-wire box');
  want(/No way back kept/.test(E['fw-note'].textContent), 'ours, no way back: says so: ' + E['fw-note'].textContent);
  want(where(), 'and where V4.9.1 is');
  calls.length = 0;
  b.onclick();
  var inst = calls.filter(function (c) { return c.path === '/api/install'; });
  want(calls.some(function (c) { return /^\/api\/image\?restore=0/.test(c.path) && c.post; }), 'the image goes up');
  want(inst.length === 1 && inst[0].body.source === 0 && inst[0].body.confirm === 'INSTALL', 'then /api/install source 0: ' + JSON.stringify(inst));
  at('stock', false);
  b = pick(false);
  want(b && b.textContent === 'Choose the stock file…', 'stock, no way back: the way back first: ' + (b && b.textContent));
  want(where(), 'stock: where V4.9.1 is');
  at('none', false);
  b = pick(false);
  want(b && b.textContent === 'Choose the stock file…', 'unknown, no way back: the way back first: ' + (b && b.textContent));
  at('ours', false);
  b = pick(true);
  want(b && b.textContent === 'Keep it as the way back', 'stock image, none kept: kept, not put back: ' + (b && b.textContent));
  want(E['restore-stock'].hidden, 'no Put stock back without the way back');
  at('ours', true);
  b = pick(false);
  want(b && b.textContent === 'Install on the meter' && !where(), 'way back kept: Install, no pointer');
  want(!E['restore-stock'].hidden, 'way back kept: Put stock back');
  want(E['wb-where-a'].href === OO.WAY_BACK_URL, 'the link is the way back\'s address: ' + E['wb-where-a'].href);
  want(!thrown.length, 'nothing threw: ' + thrown.join('; '));
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web the way back: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 12. the restart message goes once the page is back with a running Link
#    (issue #57), even when its version didn't change and the asking had
#    run out during a long download.
drive=$(mktemp)
cat > "$drive" <<'JS'
;(function () {
  var fail = [], thrown = [];
  function want(c, what) { if (!c) fail.push(what); }
  function now(v) { return { then: function (f) { try { var r = f(v); return r && r.then ? r : now(r); } catch (e) { thrown.push(e.message); return now(); } }, catch: function () { return this; } }; }
  function never() { return { then: function () { return never(); }, catch: function (f) { f(new Error('down')); return never(); } }; }
  var release = {}, down = false;
  fetch = function (path, o) {
    if (down) return never();
    var d = path === '/api/status' ? { fw: 'link-0.2.2+abc', node: 'm', meter: 'ours', idn: 'x', wayback: true }
          : path === '/api/release' ? release : path === '/api/ntp' ? { on: false } : { ok: true };
    return now({ json: function () { return d; } });
  };
  var bar = elements.relbar;
  sock.onopen();
  c3({ t: 'hello', fw: 'link-0.2.2+abc', node: 'm', meter: 'ours', idn: 'x' });
  release = { url: '', net: true, clock: true, checking: false, pending: false, checked_s: 30, error: '', latest: '0.2.2', tag: 'v0.2.2', notes: '',
              files: { meter: true, link: true }, newer: { link: true, meter: false }, link_ver: 'link-0.2.2', meter_ver: 'OpenOWON-0.2.2',
              job: { part: 'link', state: 'restarting', version: '0.2.2', got: 1, size: 1, error: '' } };
  elements.gear.onclick();
  want(/restarting/.test(bar.innerHTML) && bar.classList.contains('on'), 'the restart shows: ' + bar.innerHTML);
  down = true;                                       /* the Link restarts: asking fails until it gives up */
  for (var i = 0; i < 100 && timers.length; i++) timers.splice(0).forEach(function (f) { f(); });
  release = { url: '', net: true, clock: true, checking: false, pending: false, checked_s: -1, error: '', latest: '', tag: '', notes: '',
              files: {}, newer: { link: false, meter: false }, link_ver: 'link-0.2.2', meter_ver: 'OpenOWON-0.2.2',
              job: { part: 'meter', state: 'idle', version: '', got: 0, size: 0, error: '' } };
  down = false;
  sock.onopen();                                     /* back, same version */
  c3({ t: 'hello', fw: 'link-0.2.2+abc', node: 'm', meter: 'ours', idn: 'x' });
  timers.splice(0).forEach(function (f) { f(); });
  want(!bar.classList.contains('on') && !/restarting/.test(bar.innerHTML), 'back: the restart message goes: ' + bar.innerHTML);
  want(!thrown.length, 'nothing threw: ' + thrown.join('; '));
  return fail.length ? 'FAIL ' + fail.join('; ') : 'ok';
})();
JS
out=$(run esp32/web/test/smoke.js esp32/web/test/proto.js esp32/web/js/core.js esp32/web/js/app.js "$drive")
rm -f "$drive"
echo "test-web the restart message goes: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# 13. the layout (issue #57). The clock question (#banner) and the release bar
#    (#relbar) sit with the top bar in the grid's first, auto row (a column
#    of their own), so a bar showing moves no card; the cards are placed by
#    row. The reading is sized from its row (container units), never bigger
#    than before, so it can't spill over the buttons.
drive=$(mktemp)
cat > "$drive" <<'PY'
import re
html = open('esp32/web/index.html').read()
css = open('esp32/web/css/app.css').read()
desk, _, phone = css.partition('@media (max-width: 760px)')
def rule(sel, src):
    m = re.search(r'(?m)^\s*' + re.escape(sel) + r'\s*\{([^}]*)\}', src)
    return m.group(1) if m else ''
fail = []
def want(c, what):
    if not c: fail.append(what)
want(re.search(r'<div class="top">\s*<div class="bar">.*?</div>\s*<div class="banner" id="banner"></div>\s*'
               r'<div class="banner" id="relbar"></div>\s*</div>\s*<section class="card ctl">', html, re.S),
     'the bars are in .top, after the top bar and before the cards')
want(re.search(r'grid-template:\s*auto minmax\(min-content, \.78fr\) minmax\(0, 1\.4fr\)\s*/', rule('#app', desk)), '#app keeps its three rows')
top = rule('.top', desk)
want('grid-row: 1' in top and 'grid-column: 1 / -1' in top and 'flex-direction: column' in top, '.top: row 1, every column, a column of bars')
want('grid-row: 2' in rule('.ctl', desk) and 'grid-row: 2' in rule('.stats', desk) and 'grid-row: 3' in rule('.chart', desk), 'the cards placed by row')
want('grid-column' not in rule('.banner', desk), 'a bar is no grid item of its own')
want('container-type: size' in rule('.readrow', desk), '.readrow is a size container')
fs = re.findall(r'font-size:\s*([^;]+);', rule('.reading', desk))
want(len(fs) == 2 and fs[0] == 'min(6.6vw, 10.5vh)' and fs[1].startswith('min(6.6vw, 10.5vh, ') and 'cqh' in fs[1],
     '.reading: today\'s size, then the same bounded by its row (cqh): ' + str(fs))
want('container-type: normal' in rule('.readrow', phone), 'the phone layout\'s .readrow sizes from its content')
want('contain: size' in rule('.stats', desk) and 'contain: none' in rule('.stats', phone), '.stats is size-contained on the desk only (its canvas would size the row)')
print('FAIL ' + '; '.join(fail) if fail else 'ok')
PY
out=$(python3 "$drive")
rm -f "$drive"
echo "test-web layout rules: $out"
case "$out" in ok*) ;; *) exit 1 ;; esac
# ... and in a real browser when one is here (headless Chrome, or the
# headless shell Playwright keeps): every window shape, each bar on.
chrome=${CHROME:-}
for c in "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" "/Applications/Chromium.app/Contents/MacOS/Chromium" \
         "$HOME"/Library/Caches/ms-playwright/chromium_headless_shell-*/chrome-headless-shell-*/chrome-headless-shell \
         "$(command -v chromium 2>/dev/null)" "$(command -v google-chrome 2>/dev/null)"; do
  [ -z "$chrome" ] && [ -n "$c" ] && [ -x "$c" ] && chrome=$c
done
if [ -z "$chrome" ]; then echo "test-web layout in a browser: no headless Chrome here, skipped"; exit 0; fi
page=$(mktemp -d)
cp -R esp32/web/css esp32/web/js esp32/web/test "$page"/
sed -e 's#"/css/#"css/#; s#"/js/#"js/#g; s#<script src="js/app.js"></script>#&<script src="test/layout.js"></script>#' esp32/web/index.html > "$page"/index.html
bad=0; n=0
# A profile of its own: with the default one, Chrome hands the request to
# the browser that is already running and waits for it (it hung `make check`
# for two hours on 2026-12-25). A watchdog, too, so a stuck Chrome cannot
# hold the whole check up.
probe() {   # the window size, the bars -> the page's answer
  ( "$chrome" --headless --disable-gpu --hide-scrollbars --user-data-dir="$page/chrome" \
      --window-size="$1" --virtual-time-budget=2000 \
      --dump-dom "file://$page/index.html?bars=$2&theme=phosphor" > "$page/dom" 2>/dev/null ) &
  pid=$!
  ( sleep 30; kill "$pid" 2>/dev/null ) & watchdog=$!
  wait "$pid" 2>/dev/null
  kill "$watchdog" 2>/dev/null
  sed -n 's/.*<pre id="probe">\([^<]*\).*/\1/p' "$page/dom"
}
for size in 1440,900 1920,1080 1280,720 1000,640 820,900 1440,520 390,844; do
  for bars in "" clock rel clock,rel; do
    out=$(probe "$size" "$bars")
    n=$((n + 1))
    case "$out" in ok*) ;; *) echo "test-web layout $size bars=$bars: ${out:-FAIL no answer}"; bad=1 ;; esac
  done
done
rm -rf "$page"
echo "test-web layout in a browser: $([ $bad = 0 ] && echo "ok $n shapes" || echo FAIL)"
exit $bad
