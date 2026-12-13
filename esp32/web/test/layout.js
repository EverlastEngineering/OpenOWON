/* The page's layout in a real browser (issue #57), loaded after app.js by
 * scripts/test-web.sh in headless Chrome: ?bars=clock,rel shows the clock
 * question and the release bar, then the boxes are measured. Writes
 * "ok ..." or "FAIL ..." into <pre id="probe">. */
(function () {
  var q = location.search, fail = [];
  function $(s) { return document.querySelector(s); }
  function R(s) { return $(s).getBoundingClientRect(); }
  function want(c, what) { if (!c) fail.push(what); }
  function apart(a, b) { return a.bottom <= b.top + 0.5 || b.bottom <= a.top + 0.5 || a.right <= b.left + 0.5 || b.right <= a.left + 0.5; }
  if (/bars=[^&]*clock/.test(q)) {
    $('#banner').innerHTML = 'The meter\'s clock is 340 days out. <button class="btn" data-clk="sync">Sync</button> <button class="btn" data-clk="leave">Leave it</button>';
    $('#banner').classList.add('on');
  }
  if (/bars=[^&]*rel/.test(q)) {
    $('#relbar').innerHTML = 'The Link firmware 0.2.2 is checked and selected: the Link is restarting, and this page reconnects.';
    $('#relbar').classList.add('on');
  }
  var m = /theme=(\w+)/.exec(q); if (m) document.body.dataset.theme = m[1];
  setTimeout(function () {
    var phone = innerWidth <= 760, rd = R('#readwrap'), ctl = R('.ctl'), chart = R('.chart'), stats = R('.stats'), hist = R('#hist');
    var font = parseFloat(getComputedStyle($('#readwrap')).fontSize);
    want(font >= Math.min(40, phone ? 0.15 * innerWidth : Math.min(0.066 * innerWidth, 0.105 * innerHeight)), 'the reading too small: ' + font);
    want(font <= Math.max(phone ? 0.15 * innerWidth : Math.min(0.066 * innerWidth, 0.105 * innerHeight), 0) + 0.5, 'the reading no bigger than before: ' + font);
    ['#fns', '.bg', '.side', '.ctlrow'].forEach(function (s) { want(apart(rd, R(s)), 'the reading overlaps ' + s); });
    want(rd.left >= ctl.left && rd.right <= ctl.right + 0.5 && rd.top >= ctl.top && rd.bottom <= ctl.bottom + 0.5, 'the reading leaves its card');
    ['#banner', '#relbar'].forEach(function (s) {
      var h = R(s).height;
      if ($(s).classList.contains('on')) want(h > 0 && h <= (phone ? 120 : 76), s + ' one or two lines, not ' + Math.round(h) + ' px');
      else want(h === 0, s + ' hidden takes no room');
    });
    if (!phone) {
      /* the proportions hold, unless a short window has the reading at its floor */
      var r = ctl.height / chart.height, floor = R('.readrow').height < 64.5;
      want(Math.abs(r - 0.78 / 1.4) < 0.01 || (r > 0.78 / 1.4 && floor), 'the cards keep their proportions: ' + r.toFixed(3));
      want(Math.abs(ctl.top - stats.top) < 0.5 && Math.abs(ctl.bottom - stats.bottom) < 0.5, 'controls and statistics share a row');
      want(chart.top > ctl.bottom, 'the chart below them');
      if (innerHeight >= 860) want(hist.height > 20 && hist.bottom <= stats.bottom + 0.5, 'the histogram fits its card');
    }
    var o = document.createElement('pre'); o.id = 'probe';
    o.textContent = fail.length ? 'FAIL ' + fail.join('; ') : 'ok font=' + Math.round(font) + ' cards=' + Math.round(ctl.top) + '+' + Math.round(ctl.height) + ' chart=' + Math.round(chart.height) + ' hist=' + Math.round(hist.height);
    document.body.appendChild(o);
  }, 600);
})();
