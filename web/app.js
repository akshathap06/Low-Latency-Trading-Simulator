// Live demo driver: loads engine.wasm (the C++ pipeline), animates it, and
// runs an in-browser throughput benchmark. No dependencies.
(async () => {
  const $ = (id) => document.getElementById(id);
  const FIELDS = 7; // mid, fast, slow, side, equity, position, fill_price
  const WINDOW = 700; // points kept on screen

  // --- WebAssembly + minimal WASI shim (the engine imports only clock_time_get) ---
  let memory;
  const wasi = {
    clock_time_get(_id, _precision, outPtr) {
      new DataView(memory.buffer).setBigUint64(outPtr, BigInt(Math.round(performance.now() * 1e6)), true);
      return 0;
    },
  };
  const bytes = await (await fetch("engine.wasm")).arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi });
  const E = instance.exports;
  memory = E.memory;
  E._initialize();

  // --- state -------------------------------------------------------------------
  let points = [];
  let seed = 42;
  let paused = false;
  const SPEEDS = [8, 24, 150, 600, 3000, 15000, 80000]; // events per frame

  const ctl = {
    speed: $("speed"), fast: $("fast"), slow: $("slow"), thr: $("thr"), maxpos: $("maxpos"),
  };
  const fmtInt = new Intl.NumberFormat("en-US");
  const fmtUsd = (v) => (v < 0 ? "-$" : "$") + Math.abs(v).toLocaleString("en-US", { maximumFractionDigits: 0 });

  function syncOutputs() {
    $("speed-o").textContent = compact(SPEEDS[+ctl.speed.value] * 60) + "/s";
    $("fast-o").textContent = ctl.fast.value;
    $("slow-o").textContent = ctl.slow.value;
    $("thr-o").textContent = ctl.thr.value;
    $("maxpos-o").textContent = ctl.maxpos.value;
  }
  function compact(n) {
    if (n >= 1e6) return (n / 1e6).toFixed(n >= 1e7 ? 0 : 1) + "M";
    if (n < 1e3) return String(Math.round(n));
    if (n >= 1e4) return (n / 1e3).toFixed(0) + "k";
    if (n >= 1e3) return (n / 1e3).toFixed(1) + "k";
    return String(n);
  }
  function stride() {
    return Math.max(1, Math.round(SPEEDS[+ctl.speed.value] / 8));
  }
  function reset() {
    if (+ctl.slow.value <= +ctl.fast.value) ctl.slow.value = +ctl.fast.value + 10;
    syncOutputs();
    E.llt_reset(seed, +ctl.fast.value, +ctl.slow.value, +ctl.thr.value, 100, +ctl.maxpos.value, stride());
    points = [];
    E.llt_advance(+ctl.slow.value + 50); // warm the slow MA so the chart starts meaningful
    E.llt_points_clear();
  }

  // --- drawing -------------------------------------------------------------------
  function setupCanvas(c) {
    const dpr = window.devicePixelRatio || 1;
    const r = c.getBoundingClientRect();
    if (c.width !== Math.round(r.width * dpr) || c.height !== Math.round(r.height * dpr)) {
      c.width = Math.round(r.width * dpr);
      c.height = Math.round(r.height * dpr);
    }
    const g = c.getContext("2d");
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    return { g, w: r.width, h: r.height };
  }
  const css = (v) => getComputedStyle(document.documentElement).getPropertyValue(v).trim();
  const C = { text: css("--text"), muted: css("--muted"), line: css("--line"), green: css("--green"), red: css("--red"), amber: css("--amber"), violet: css("--violet"), blue: css("--blue") };

  function drawSeries(g, xs, ys, color, width) {
    g.strokeStyle = color;
    g.lineWidth = width;
    g.beginPath();
    for (let i = 0; i < xs.length; i++) (i ? g.lineTo : g.moveTo).call(g, xs[i], ys[i]);
    g.stroke();
  }
  function grid(g, w, h, lo, hi, pad, fmt) {
    g.font = "11px ui-monospace, Menlo, monospace";
    g.fillStyle = C.muted;
    g.strokeStyle = C.line;
    g.lineWidth = 1;
    for (let i = 0; i <= 4; i++) {
      const y = pad + (h - 2 * pad) * (i / 4);
      g.beginPath(); g.moveTo(0, y); g.lineTo(w - 58, y); g.stroke();
      g.fillText(fmt(hi - (hi - lo) * (i / 4)), w - 54, y + 4);
    }
  }

  function drawPrice() {
    const { g, w, h } = setupCanvas($("price"));
    g.clearRect(0, 0, w, h);
    if (points.length < 2) return;
    const pad = 14, plotW = w - 64;
    let lo = Infinity, hi = -Infinity;
    for (const p of points) { lo = Math.min(lo, p[0], p[2]); hi = Math.max(hi, p[0], p[2]); }
    const span = Math.max(hi - lo, 0.05); lo -= span * 0.06; hi += span * 0.06;
    grid(g, w, h, lo, hi, pad, (v) => v.toFixed(2));
    const X = (i) => (i / (WINDOW - 1)) * plotW + (WINDOW - points.length) / (WINDOW - 1) * plotW;
    const Y = (v) => pad + (1 - (v - lo) / (hi - lo)) * (h - 2 * pad);
    const xs = points.map((_, i) => X(i));
    drawSeries(g, xs, points.map((p) => Y(p[2])), C.violet, 1.5);
    drawSeries(g, xs, points.map((p) => Y(p[1])), C.amber, 1.5);
    drawSeries(g, xs, points.map((p) => Y(p[0])), C.text, 1);
    for (let i = 0; i < points.length; i++) {
      const p = points[i];
      if (!p[3]) continue;
      const x = xs[i], y = Y(p[6] || p[0]), up = p[3] > 0;
      g.fillStyle = up ? C.green : C.red;
      g.beginPath();
      if (up) { g.moveTo(x, y + 4); g.lineTo(x - 5, y + 12); g.lineTo(x + 5, y + 12); }
      else { g.moveTo(x, y - 4); g.lineTo(x - 5, y - 12); g.lineTo(x + 5, y - 12); }
      g.fill();
    }
  }

  let eqHistory = [];
  function drawEquity() {
    const { g, w, h } = setupCanvas($("equity"));
    g.clearRect(0, 0, w, h);
    if (eqHistory.length < 2) return;
    const pad = 10, plotW = w - 64;
    let lo = Math.min(0, ...eqHistory), hi = Math.max(0, ...eqHistory);
    const span = Math.max(hi - lo, 10); lo -= span * 0.08; hi += span * 0.08;
    grid(g, w, h, lo, hi, pad, (v) => fmtUsd(v));
    const X = (i) => (i / (eqHistory.length - 1)) * plotW;
    const Y = (v) => pad + (1 - (v - lo) / (hi - lo)) * (h - 2 * pad);
    g.strokeStyle = C.muted; g.setLineDash([3, 4]);
    g.beginPath(); g.moveTo(0, Y(0)); g.lineTo(plotW, Y(0)); g.stroke(); g.setLineDash([]);
    const last = eqHistory[eqHistory.length - 1];
    const color = last >= 0 ? C.green : C.red;
    g.beginPath();
    eqHistory.forEach((v, i) => (i ? g.lineTo(X(i), Y(v)) : g.moveTo(X(i), Y(v))));
    g.strokeStyle = color; g.lineWidth = 1.5; g.stroke();
    g.lineTo(plotW, Y(0)); g.lineTo(0, Y(0)); g.closePath();
    g.globalAlpha = 0.12; g.fillStyle = color; g.fill(); g.globalAlpha = 1;
  }

  function setVal(id, text, cls) {
    const el = $(id);
    el.textContent = text;
    el.className = "v" + (cls ? " " + cls : "");
  }
  function updateStats() {
    const s = (i) => E.llt_stat(i);
    setVal("s-events", fmtInt.format(s(0)));
    const pos = s(8);
    setVal("s-pos", (pos > 0 ? "+" : "") + pos, pos > 0 ? "pos" : pos < 0 ? "neg" : "");
    setVal("s-sig", `${compact(s(1))} / ${compact(s(2))}`);
    setVal("s-orders", `${compact(s(3))} · ${compact(s(4))}`);
    const eq = s(6);
    setVal("s-eq", fmtUsd(eq), eq >= 0 ? "pos" : "neg");
    setVal("s-dd", fmtUsd(-s(7)), "neg");
    $("eqlabel").textContent = `realized ${fmtUsd(s(5))}`;
  }

  // Animated ring indicators: a token travels feed -> ... -> P&L each frame.
  const rings = [...document.querySelectorAll(".ring")];
  rings.forEach((r) => { r.innerHTML = "<i></i><i></i><i></i><i></i> "; });
  let tick = 0;
  function pulseRings() {
    tick++;
    rings.forEach((r, ri) => r.querySelectorAll("i").forEach((d, di) => d.classList.toggle("on", (tick + ri * 4 + di) % 12 < 2)));
  }

  // --- main loop ---------------------------------------------------------------------
  let frame = 0;
  function loop() {
    if (!paused) {
      E.llt_advance(SPEEDS[+ctl.speed.value]);
      const n = E.llt_points_count();
      if (n) {
        const view = new Float64Array(memory.buffer, E.llt_points_ptr(), n * FIELDS);
        for (let i = 0; i < n; i++) points.push(view.subarray(i * FIELDS, i * FIELDS + FIELDS).slice());
        E.llt_points_clear();
        if (points.length > WINDOW) points.splice(0, points.length - WINDOW);
      }
      if (frame++ % 3 === 0) {
        eqHistory.push(E.llt_stat(6));
        if (eqHistory.length > 400) eqHistory.shift();
      }
      pulseRings();
      drawPrice();
      drawEquity();
      updateStats();
    }
    requestAnimationFrame(loop);
  }

  // --- controls ------------------------------------------------------------------------
  ctl.speed.addEventListener("input", () => { syncOutputs(); E.llt_set_stride(stride()); E.llt_points_clear(); points = []; });
  for (const k of ["fast", "slow", "thr", "maxpos"]) ctl[k].addEventListener("change", () => { eqHistory = []; reset(); });
  for (const k of ["fast", "slow", "thr", "maxpos"]) ctl[k].addEventListener("input", syncOutputs);
  $("pause").addEventListener("click", () => { paused = !paused; $("pause").textContent = paused ? "Resume" : "Pause"; });
  $("reset").addEventListener("click", () => { seed = (Math.random() * 1e9) | 0; eqHistory = []; reset(); });

  // --- in-browser benchmark -----------------------------------------------------------
  $("bench").addEventListener("click", async () => {
    const btn = $("bench");
    btn.disabled = true;
    const wasPaused = paused;
    paused = true;
    const total = 10_000_000, chunk = 500_000;
    let elapsed = 0;
    $("b-rate").innerHTML = `…<small> events/s</small>`;
    for (let done = 0; done < total; done += chunk) {
      const t0 = performance.now();
      const errors = E.llt_benchmark(chunk);
      elapsed += performance.now() - t0;
      if (errors) throw new Error("sequence error");
      $("b-bar").style.width = `${((done + chunk) / total) * 100}%`;
      await new Promise((r) => setTimeout(r, 0)); // let the page repaint
    }
    const rate = total / (elapsed / 1000);
    $("b-rate").innerHTML = `${(rate / 1e6).toFixed(1)}M<small> events/s</small>`;
    $("b-detail").textContent = `10,000,000 events through 4 stages in ${elapsed.toFixed(0)} ms (${(elapsed * 1e6 / total).toFixed(0)} ns/event), 0 sequence errors. Single thread, WebAssembly, your machine.`;
    btn.disabled = false;
    btn.textContent = "Run again";
    paused = wasPaused;
  });

  // --- native results from CI --------------------------------------------------------
  try {
    const r = await (await fetch("results/summary.json")).json();
    const ns = (v) => (v >= 1e6 ? (v / 1e6).toFixed(2) + " ms" : v >= 1e3 ? (v / 1e3).toFixed(2) + " µs" : v + " ns");
    const rows = [
      ["Pipeline throughput (10M events)", compact(Math.round(r.pipeline_max.throughput)) + " ev/s"],
      ["Ring throughput (2 threads)", compact(Math.round(r.ring.throughput)) + " msg/s"],
      ["Ring hop latency p50 / p99", `${ns(r.ring.hop_ns.p50)} / ${ns(r.ring.hop_ns.p99)}`],
      [`E2E latency @ ${compact(r.pipeline_paced.target_rate)} ev/s p50`, ns(r.pipeline_paced.latency_ns.p50)],
      [`E2E latency @ ${compact(r.pipeline_paced.target_rate)} ev/s p99`, ns(r.pipeline_paced.latency_ns.p99)],
      ["Sweep configurations", String(r.sweep_configs)],
    ];
    $("native-table").innerHTML = "<tr><th>metric</th><th class='r'>result</th></tr>" + rows.map(([k, v]) => `<tr><td>${k}</td><td class="r">${v}</td></tr>`).join("");
    $("native-note").textContent = r.machine || "";
  } catch {
    $("native-table").innerHTML = "<tr><td>See the README for native benchmark results.</td></tr>";
  }

  syncOutputs();
  reset();
  addEventListener("resize", () => { drawPrice(); drawEquity(); });
  requestAnimationFrame(loop);
})();
