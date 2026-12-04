// Smoke test for web/engine.wasm under Node: runs the live-demo API and the
// in-browser benchmark path, and fails on any sequence error.
import fs from "node:fs";

let memory;
const wasi = {
  clock_time_get(_id, _p, out) {
    new DataView(memory.buffer).setBigUint64(out, BigInt(Math.round(performance.now() * 1e6)), true);
    return 0;
  },
};
const { instance } = await WebAssembly.instantiate(fs.readFileSync(new URL("../web/engine.wasm", import.meta.url)), {
  wasi_snapshot_preview1: wasi,
});
const e = instance.exports;
memory = e.memory;
e._initialize();

e.llt_reset(42, 20, 100, 1, 100, 500, 10);
e.llt_advance(200_000);
const booked = e.llt_stat(0);
if (booked !== 200_000) throw new Error(`expected 200000 booked, got ${booked}`);
if (e.llt_points_count() === 0) throw new Error("no chart points recorded");
if (e.llt_stat(1) === 0 || e.llt_stat(2) === 0) throw new Error("strategy produced no signals");

const n = 5_000_000;
const t0 = performance.now();
const seqErrors = e.llt_benchmark(n);
const ms = performance.now() - t0;
if (seqErrors !== 0) throw new Error(`sequence errors: ${seqErrors}`);
console.log(`wasm ok: ${n} events in ${ms.toFixed(0)} ms (${(n / ms / 1e3).toFixed(1)}M events/s single-threaded)`);
