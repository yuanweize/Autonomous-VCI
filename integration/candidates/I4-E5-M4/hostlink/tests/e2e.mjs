// End-to-end UI test of both host links against the HOST SIMULATOR (build/vl_hostd).
// SIMULATION ONLY: two loopback listeners stand in for the USB-NCM and Wi-Fi links. This proves the
// shared UI + vl_core flow (pair -> version/link status -> SIMDIAG-1 -> unplug/replug -> reboot),
// not USB enumeration, not a radio, not a phone or a Windows/macOS network stack.
//   NODE_PATH=<dir containing playwright-core> node hostlink/tests/e2e.mjs [--chrome <path>]
import { spawn } from "node:child_process";
import { createRequire } from "node:module";
import fs from "node:fs";
import path from "node:path";
import os from "node:os";
import { fileURLToPath } from "node:url";

const require = createRequire(import.meta.url);
const { chromium } = require("playwright-core");
const HERE = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(HERE, "..");
const BIN = path.join(ROOT, "build", "vl_hostd");
const UI = path.join(ROOT, "ui", "index.html");
const DATA = JSON.parse(fs.readFileSync(path.join(ROOT, "sim", "simdiag-1.json"), "utf8"));
const argChrome = process.argv.indexOf("--chrome");
const CHROME = argChrome > 0 ? process.argv[argChrome + 1] : "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome";
const STAMP = new Date().toISOString().replace(/[-:]/g, "").replace(/\..*/, "Z");
const OUT = path.join(ROOT, "logs", "e2e-" + STAMP);
fs.mkdirSync(OUT, { recursive: true });
const results = [];
let failed = 0;
function check(name, ok, detail = "") {
  results.push({ name, ok: !!ok, detail });
  if (!ok) failed++;
  console.log((ok ? "PASS " : "FAIL ") + name + (detail ? "  " + detail : ""));
}
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const base = 20000 + Math.floor(Math.random() * 20000);

function startd(state, usb, wifi, extra = []) {
  const args = ["--state", state, "--ui", UI, ...extra];
  if (usb) args.push("--usb", String(usb));
  if (wifi) args.push("--wifi", String(wifi));
  const p = spawn(BIN, args, { stdio: ["ignore", "pipe", "pipe"] });
  const log = fs.createWriteStream(path.join(OUT, "hostd.log"), { flags: "a" });
  p.stderr.pipe(log);
  return new Promise((res, rej) => {
    let buf = "";
    p.stdout.on("data", (d) => {
      buf += d;
      const m = buf.match(/READY usb=(\d+) wifi=(\d+) pin=(\d{8}) fresh=(\d) boot=(\d+)/);
      if (m) { log.write(m[0].replace(/pin=\d+/, "pin=<redacted>") + "\n"); res({ p, pin: m[3], fresh: m[4] === "1", boot: +m[5] }); }
    });
    p.on("exit", (c) => rej(new Error("hostd exit " + c)));
  });
}
async function waitState(page, want, ms) {
  const t0 = Date.now();
  while (Date.now() - t0 < ms) {
    if ((await page.evaluate(() => document.body.dataset.state)) === want) return Date.now() - t0;
    await sleep(50);
  }
  return -1;
}
async function stamp(page, file, caption) {
  await page.evaluate((c) => {
    let d = document.getElementById("__sim_stamp");
    if (!d) { d = document.createElement("div"); d.id = "__sim_stamp"; document.body.appendChild(d); }
    d.textContent = c;
    d.style.cssText = "position:absolute;left:0;right:0;top:0;padding:6px;background:#cf222e;color:#fff;font:bold 13px system-ui;text-align:center;z-index:9";
  }, caption);
  await page.screenshot({ path: path.join(OUT, file), fullPage: true });
}
async function simMatches(page) {
  const v = await page.evaluate(() => ({ seq: +document.getElementById("seq").textContent, rpm: +document.getElementById("live-rpm").textContent,
    c: +document.getElementById("live-coolant").textContent, b: document.getElementById("live-batt").textContent, sha: document.getElementById("simsha").textContent }));
  const row = DATA.live[v.seq % DATA.live.length];
  return { ok: row.rpm === v.rpm && row.coolant_c === v.c && (row.battery_cv / 100).toFixed(2) === v.b, v, row };
}
async function pair(page, pin, label) {
  await page.fill("#pin", pin);
  await page.fill("#label", label);
  await page.click("#pairbtn");
}

// One full link scenario: first connection + pairing -> status -> SIM -> unplug/replug -> reboot -> logout.
async function scenario(browser, name, kind, ctxOpts) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "vci-e2e-"));
  const state = path.join(dir, "state.bin");
  const usb = kind === "usb" ? base + 1 : 0, wifi = kind === "wifi" ? base + 2 : 0;
  const port = usb || wifi;
  let d = await startd(state, usb, wifi);
  check(`${name}: fresh identity on first boot`, d.fresh && d.boot === 1);
  const ctx = await browser.newContext(ctxOpts);
  const page = await ctx.newPage();
  await page.goto(`http://127.0.0.1:${port}/`);
  check(`${name}: first connection shows pairing`, (await waitState(page, "unpaired", 4000)) >= 0);
  check(`${name}: link label`, (await page.textContent("#link")) === (kind === "usb" ? "USB 网卡" : "Wi-Fi"));
  const wrong = d.pin === "00000000" ? "11111111" : "00000000";
  await pair(page, wrong, "e2e wrong");
  await page.waitForFunction(() => document.getElementById("err").textContent.length > 0, null, { timeout: 4000 });
  check(`${name}: wrong PIN refused`, /不正确/.test(await page.textContent("#err")), await page.textContent("#err"));
  const t0 = Date.now();
  await pair(page, d.pin, "e2e " + kind);
  const tOnline = await waitState(page, "online", 5000);
  check(`${name}: paired and online`, tOnline >= 0, `${Date.now() - t0} ms`);
  const fw = await page.textContent("#fw");
  check(`${name}: box version shown`, fw.startsWith("hostlink-"), fw);
  check(`${name}: current link`, (await page.textContent("#curlink")).includes(kind === "usb" ? "USB" : "Wi-Fi"));
  check(`${name}: vehicle side gated, PHY in reset (no adapter)`, /CAN\/K 发送已闸断/.test(await page.textContent("#vehicle")) && /以太网 PHY 复位/.test(await page.textContent("#vehicle")) && /未检测到/.test(await page.textContent("#vprofile")));
  await sleep(1300);
  const s1 = await simMatches(page);
  check(`${name}: SIMDIAG-1 values match dataset row`, s1.ok && s1.v.sha === (await page.evaluate(() => document.getElementById("simsha").textContent)), JSON.stringify(s1.v));
  await stamp(page, `${kind}-1-online.png`, `HOST SIMULATION (127.0.0.1) · ${name} · NOT A DEVICE / USB / RADIO TEST`);
  // Unplug / AP down
  d.p.kill(kind === "usb" ? "SIGUSR1" : "SIGUSR2");
  const tOff = await waitState(page, "offline", 4000);
  check(`${name}: link loss detected`, tOff >= 0, `${tOff} ms`);
  await stamp(page, `${kind}-2-offline.png`, `HOST SIMULATION · ${name} · link removed`);
  await sleep(3000);
  d.p.kill(kind === "usb" ? "SIGUSR1" : "SIGUSR2");
  const tBack = await waitState(page, "online", 8000);
  check(`${name}: reconnect after replug without re-pairing`, tBack >= 0, `${tBack} ms`);
  check(`${name}: reconnect counted`, +(await page.textContent("#reconnects")) >= 1);
  // Reboot (power cycle): kill -9, restart with the same NVS file.
  d.p.kill("SIGKILL");
  check(`${name}: reboot detected as link loss`, (await waitState(page, "offline", 4000)) >= 0);
  await sleep(1500);
  d = await startd(state, usb, wifi);
  check(`${name}: identity kept across reboot`, !d.fresh && d.boot === 2);
  const tReboot = await waitState(page, "online", 8000);
  check(`${name}: token survives reboot`, tReboot >= 0, `${tReboot} ms`);
  await page.waitForFunction(() => document.getElementById("boot").textContent === "2", null, { timeout: 4000 }).catch(() => {});
  check(`${name}: boot count 2 shown`, (await page.textContent("#boot")) === "2");
  const s2 = await simMatches(page);
  check(`${name}: SIMDIAG-1 after reboot`, s2.ok, JSON.stringify(s2.v));
  // Refusals visible from the browser origin.
  const r = await page.evaluate(async () => {
    const t = localStorage.getItem(Object.keys(localStorage).find((k) => k.startsWith("vci-token:")));
    const a = await fetch("/api/vehicle/can/send", { method: "POST", headers: { Authorization: "Bearer " + t }, body: "{}" });
    const b = await fetch("/api/fw", { method: "POST", headers: { Authorization: "Bearer " + t }, body: "x" });
    return [a.status, b.status];
  });
  check(`${name}: unknown vehicle command 404, firmware upload refused 403`, r[0] === 404 && r[1] === 403, JSON.stringify(r));
  // r15 status: DLC pin 8 activation locked in this image; supply policy follows the link that is up.
  const st = await page.evaluate(async () => {
    const t = localStorage.getItem(Object.keys(localStorage).find((k) => k.startsWith("vci-token:")));
    return (await fetch("/api/status", { headers: { Authorization: "Bearer " + t } })).json();
  });
  check(`${name}: activation locked and off`, st.activation && st.activation.available === false && st.activation.state === "off", JSON.stringify(st.activation));
  check(`${name}: Wi-Fi TX cap <= 15 dBm`, st.power && st.power.wifi_max_dbm <= 15, JSON.stringify(st.power));
  check(`${name}: SoftAP not allowed while the USB link is configured`, !st.links.usb.mounted || st.power.softap_allowed === false, JSON.stringify(st.power));
  check(`${name}: UI shows activation not driven`, ((await page.textContent("#act")) || "").includes("未输出"));
  await stamp(page, `${kind}-3-after-reboot.png`, `HOST SIMULATION · ${name} · after simulated reboot`);
  await page.click("#logout");
  check(`${name}: logout returns to pairing`, (await waitState(page, "unpaired", 4000)) >= 0);
  await ctx.close();
  d.p.kill("SIGKILL");
  fs.rmSync(dir, { recursive: true, force: true });
  return { tOff, tBack, tReboot };
}

async function independence(browser) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "vci-e2e-"));
  const state = path.join(dir, "state.bin");
  const usb = base + 11, wifi = base + 12;
  const d = await startd(state, usb, wifi);
  const cu = await browser.newContext(), cw = await browser.newContext({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true });
  const pu = await cu.newPage(), pw = await cw.newPage();
  await pu.goto(`http://127.0.0.1:${usb}/`);
  await pw.goto(`http://127.0.0.1:${wifi}/`);
  await waitState(pu, "unpaired", 4000);
  await waitState(pw, "unpaired", 4000);
  await pair(pu, d.pin, "laptop usb");
  await pair(pw, d.pin, "phone wifi");
  check("both: both links paired and online", (await waitState(pu, "online", 5000)) >= 0 && (await waitState(pw, "online", 5000)) >= 0);
  d.p.kill("SIGUSR1"); // USB unplugged, Wi-Fi stays
  const off = await waitState(pu, "offline", 4000);
  await sleep(2500);
  const wState = await pw.evaluate(() => document.body.dataset.state);
  check("both: USB loss does not disturb Wi-Fi client", off >= 0 && wState === "online", `wifi=${wState}`);
  const usbShown = await pw.textContent("#usb");
  check("both: Wi-Fi client sees USB link down", /未接 VBUS/.test(usbShown), usbShown);
  d.p.kill("SIGUSR1");
  check("both: USB client recovers", (await waitState(pu, "online", 8000)) >= 0);
  d.p.kill("SIGUSR2"); // AP down, USB stays
  await waitState(pw, "offline", 4000);
  await sleep(2500);
  check("both: Wi-Fi loss does not disturb USB client", (await pu.evaluate(() => document.body.dataset.state)) === "online");
  d.p.kill("SIGUSR2");
  check("both: Wi-Fi client recovers", (await waitState(pw, "online", 8000)) >= 0);
  await stamp(pw, "both-wifi-phone-viewport.png", "HOST SIMULATION · phone-size viewport in desktop Chrome · NOT AN iPHONE/ANDROID TEST");
  await stamp(pu, "both-usb.png", "HOST SIMULATION · USB link stand-in · NOT USB ENUMERATION");
  await cu.close(); await cw.close();
  d.p.kill("SIGKILL");
  fs.rmSync(dir, { recursive: true, force: true });
}

async function groundWarning(browser) {
  // USB data link + vehicle supply present -> UI must show the ground-loop warning; Wi-Fi link must not.
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "vci-e2e-"));
  const d = await startd(path.join(dir, "s.bin"), base + 31, base + 32, ["--prot-mv", "13200"]);
  const ctx = await browser.newContext();
  const pu = await ctx.newPage(), pw = await ctx.newPage();
  for (const [pg, port] of [[pu, base + 31], [pw, base + 32]]) {
    await pg.goto(`http://127.0.0.1:${port}/`);
    await waitState(pg, "unpaired", 4000);
    await pair(pg, d.pin, "ground test");
    await waitState(pg, "online", 5000);
  }
  await sleep(1200);
  const u = await pu.evaluate(() => !document.getElementById("groundwarn").classList.contains("hide"));
  const w = await pw.evaluate(() => !document.getElementById("groundwarn").classList.contains("hide"));
  check("ui: ground-loop warning on USB link with vehicle supply", u === true);
  check("ui: no ground-loop warning on Wi-Fi link", w === false);
  await stamp(pu, "usb-ground-warning.png", "HOST SIMULATION · USB link + simulated vehicle supply 13.2 V · warning text");
  await ctx.close();
  d.p.kill("SIGKILL");
  fs.rmSync(dir, { recursive: true, force: true });
}

async function cryptoParity(browser) {
  const ctx = await browser.newContext();
  const page = await ctx.newPage();
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "vci-e2e-"));
  const d = await startd(path.join(dir, "s.bin"), base + 21, 0);
  await page.goto(`http://127.0.0.1:${base + 21}/`);
  const v = await page.evaluate(() => [window.vciCrypto.sha256("abc"), window.vciCrypto.hmac("Jefe", "what do ya want for nothing?"), window.isSecureContext, !!(crypto.subtle)]);
  check("ui: JS SHA-256 FIPS vector", v[0] === "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  check("ui: JS HMAC RFC 4231 vector", v[1] === "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
  check("ui: loopback origin note", true, `isSecureContext=${v[2]} subtle=${v[3]} (192.168.x.1 over http is NOT a secure context; UI does not depend on subtle)`);
  // node:http, not fetch: fetch silently drops a caller-set Host header (first run 20261221T232212Z failed on this).
  const http = await import("node:http");
  const bad = await new Promise((res) => http.get({ host: "127.0.0.1", port: base + 21, path: "/api/hello", headers: { Host: "attacker.example" } },
    (r) => { r.resume(); res(r.statusCode); }).on("error", (e) => res("err " + e.message)));
  check("ui: foreign Host header refused (DNS rebinding guard)", bad === 403, String(bad));
  await ctx.close();
  d.p.kill("SIGKILL");
  fs.rmSync(dir, { recursive: true, force: true });
}

// ---------------- hostlink-0.4.0 vehicle link (SIMULATED car, host/sim_car.c) ----------------
import net from "node:net";
function tcp(port) {
  return new Promise((res, rej) => {
    const c = net.connect(port, "127.0.0.1", () => res(c)); c.on("error", rej); c.buf = ""; c.on("data", (d) => (c.buf += d));
  });
}
async function say(c, text, wait = 400) { c.buf = ""; c.write(text); await sleep(wait); return c.buf; }
async function vtext(page, id) { return (await page.textContent("#" + id)) || ""; }
async function waitText(page, id, re, ms) { const t0 = Date.now(); while (Date.now() - t0 < ms) { if (re.test(await vtext(page, id))) return true; await sleep(100); } return false; }
async function clickMode(page, mode, port) {
  const sel = port ? `#modes button[data-mode="${mode}"][data-port="${port}"]` : `#modes button[data-mode="${mode}"]`;
  await page.waitForSelector(sel, { timeout: 4000 });
  return page.evaluate((q) => { const b = document.querySelector(q); return b && !b.disabled ? (b.click(), true) : false; }, sel);
}
async function vehicleScenario(browser) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "vci-veh-"));
  const usb = base + 31, elm = base + 32, slc = base + 33;
  let d = await startd(path.join(dir, "s.bin"), usb, 0, ["--car", "bmw", "--adapter", "bmw_f", "--accept", "2", "--elm", String(elm), "--slcan", String(slc)]);
  const ctx = await browser.newContext();
  const page = await ctx.newPage();
  page.on("dialog", (dg) => dg.type() === "prompt" ? dg.accept("CLEAR") : dg.accept());
  await page.goto(`http://127.0.0.1:${usb}/`);
  await waitState(page, "unpaired", 4000);
  await pair(page, d.pin, "e2e-vehicle");
  check("vehicle: paired", (await waitState(page, "online", 5000)) >= 0);
  check("vehicle: BMW adapter recognised from the ID resistor", await waitText(page, "vprofile", /BMW F\/G/, 4000), await vtext(page, "vprofile"));
  check("vehicle: battery and acceptance shown", /12\.6 V/.test(await vtext(page, "vbatt")) && /通信已验证/.test(await vtext(page, "vaccept")));
  check("vehicle: diag mode offered", await clickMode(page, "diag"));
  check("vehicle: diag session running, TX gate open", await waitText(page, "vehicle", /CAN\/K 发送开放/, 3000) && await waitText(page, "vsess", /内置诊断/, 3000));
  await page.waitForSelector("#diagbox:not(.hide)", { timeout: 3000 });
  await page.click('[data-job="vin"]');
  check("vehicle: VIN read over simulated D-CAN (BMW extended addressing)", await waitText(page, "jobstate", /VIN SIMVCI0F11BENCH01/, 4000), await vtext(page, "jobstate"));
  await page.click('[data-job="dtc"]');
  check("vehicle: DTC read (functional scan, multi-frame, 0x78 pending)", await waitText(page, "jobstate", /done.*故障码 2/, 8000), await vtext(page, "jobstate"));
  check("vehicle: DTC text in results", /801C20\/2F/.test(await page.textContent("#jobres")));
  await stamp(page, "vehicle-diag.png", "HOST SIMULATION · simulated BMW D-CAN ECUs (not a vehicle) · built-in read-only diagnosis");
  await page.fill("#ecu", "12");
  await page.click('[data-job="clear"]');
  check("vehicle: clear after typed CLEAR confirmation", await waitText(page, "jobres", /fault memory cleared/, 3000), await vtext(page, "jobstate"));
  const pol = await page.evaluate(async () => { const t = localStorage.getItem(Object.keys(localStorage).find((k) => k.startsWith("vci-token:")));
    const r = await fetch("/api/vehicle/job", { method: "POST", headers: { Authorization: "Bearer " + t, "Content-Type": "application/json" },
      body: JSON.stringify({ kind: "read", ecu: "12", arg: "2EF19001", confirm: true }) }); return [r.status, (await r.json()).error]; });
  check("vehicle: write request refused by policy (409)", pol[0] === 409 && /blocked/.test(pol[1]), JSON.stringify(pol));
  await page.click("#stopbtn");
  check("vehicle: stop returns to gated state", await waitText(page, "vehicle", /CAN\/K 发送已闸断/, 3000));
  // ELM327 port
  check("vehicle: ELM mode (confirm dialog)", await clickMode(page, "elm327"));
  await waitText(page, "vsess", /ELM327/, 3000);
  const c = await tcp(elm);
  await sleep(200);
  const z = await say(c, "ATZ\r");
  await say(c, "ATE0\r"); await say(c, "ATSH6F1\r"); await say(c, "ATCEA40\r");
  const vin = await say(c, "22F190\r", 600);
  const blk = await say(c, "2EF19000\r");
  check("vehicle: ELM ATZ", /ELM327 v1\.5/.test(z), JSON.stringify(z));
  check("vehicle: ELM VIN via ATSH6F1/ATCEA40 (multi-frame layout)", /014/.test(vin) && /0: 62 F1 90 53 49 4D/.test(vin), JSON.stringify(vin));
  check("vehicle: ELM write blocked", /ERR POLICY/.test(blk), JSON.stringify(blk));
  c.destroy();
  await page.click("#stopbtn");
  await waitText(page, "vsess", /无/, 3000);
  // ENET bridge (USB)
  check("vehicle: ENET over USB offered and started", await clickMode(page, "enet", "usb"));
  check("vehicle: PHY on, bridge on, pin 8 driven", await waitText(page, "vbridge", /开 · 主机 usb/, 3000) && await waitText(page, "act", /输出中/, 3000) && /以太网 PHY 工作/.test(await vtext(page, "vehicle")),
    (await vtext(page, "act")) + " | " + (await vtext(page, "vbridge")));
  check("vehicle: ENET instructions for the OEM tool", /ISTA/.test(await vtext(page, "howto")));
  await stamp(page, "vehicle-enet.png", "HOST SIMULATION · ENET bridge state only (no Ethernet frames are simulated in the browser test)");
  await page.click("#stopbtn");
  check("vehicle: ENET stop: pin 8 off, PHY reset", await waitText(page, "act", /未输出/, 3000) && await waitText(page, "vehicle", /以太网 PHY 复位/, 3000));
  // adapter pulled during a session
  await clickMode(page, "diag");
  await waitText(page, "vsess", /内置诊断/, 3000);
  d.p.kill("SIGHUP");
  check("vehicle: adapter unplug stops the session", await waitText(page, "vsess", /adapter_changed|vehicle_supply_lost|battery_low/, 4000), await vtext(page, "vsess"));
  d.p.kill("SIGHUP");
  // SLCAN on a vehicle: receive only
  await waitText(page, "vprofile", /BMW/, 4000);
  check("vehicle: SLCAN mode started", await clickMode(page, "slcan"));
  await waitText(page, "vsess", /SLCAN/, 3000);
  const sc = await tcp(slc);
  await sleep(200);
  const so = await say(sc, "S6\rO\rt7DF80201000000000000\r");
  check("vehicle: SLCAN transmit refused on a vehicle (BEL)", so.includes("\x07"), JSON.stringify(so));
  sc.destroy();
  await page.click("#stopbtn");
  await ctx.close();
  d.p.kill("SIGKILL");
  // a new unit (acceptance 0): vehicle modes offered but disabled with the gate reason
  fs.rmSync(dir, { recursive: true, force: true });
  const dir2 = fs.mkdtempSync(path.join(os.tmpdir(), "vci-veh0-"));
  d = await startd(path.join(dir2, "s.bin"), usb + 10, 0, ["--car", "obd", "--adapter", "obd2", "--accept", "0"]);
  const ctx2 = await browser.newContext({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true });
  const p2 = await ctx2.newPage();
  p2.on("dialog", (dg) => dg.accept());
  await p2.goto(`http://127.0.0.1:${usb + 10}/`);
  await waitState(p2, "unpaired", 4000);
  await pair(p2, d.pin, "e2e-new-unit");
  await waitState(p2, "online", 5000);
  await waitText(p2, "vprofile", /OBD-II/, 4000);
  const dis = await p2.evaluate(() => [...document.querySelectorAll("#modes button")].map((b) => [b.dataset.mode, b.disabled, b.textContent]));
  check("vehicle: new unit - every vehicle mode disabled with the acceptance reason", dis.length > 0 && dis.every((x) => x[1] && /台架验收|通信验证/.test(x[2])), JSON.stringify(dis));
  await stamp(p2, "vehicle-new-unit-phone.png", "HOST SIMULATION · phone viewport · unit not bench-accepted: vehicle modes locked");
  await ctx2.close();
  d.p.kill("SIGKILL");
  fs.rmSync(dir2, { recursive: true, force: true });
  // generic OBD-II at level 2
  const dir3 = fs.mkdtempSync(path.join(os.tmpdir(), "vci-veh2-"));
  d = await startd(path.join(dir3, "s.bin"), usb + 20, 0, ["--car", "obd", "--adapter", "obd2", "--accept", "2"]);
  const ctx3 = await browser.newContext();
  const p3 = await ctx3.newPage();
  await p3.goto(`http://127.0.0.1:${usb + 20}/`);
  await waitState(p3, "unpaired", 4000);
  await pair(p3, d.pin, "e2e-obd");
  await waitState(p3, "online", 5000);
  await waitText(p3, "vprofile", /OBD-II/, 4000);
  await clickMode(p3, "diag");
  await p3.waitForSelector("#diagbox:not(.hide)", { timeout: 3000 });
  await p3.click('[data-job="obd_live"]');
  check("vehicle: generic OBD-II live data (simulated engine ECU)", await waitText(p3, "jobres", /engine speed 1726 rpm/, 4000));
  await ctx3.close();
  d.p.kill("SIGKILL");
  fs.rmSync(dir3, { recursive: true, force: true });
}

const browser = await chromium.launch({ executablePath: CHROME, headless: true });
const meta = { utc: new Date().toISOString(), chrome: browser.version(), node: process.version, playwright: require("playwright-core/package.json").version,
  binary_sha256: (await import("node:crypto")).createHash("sha256").update(fs.readFileSync(BIN)).digest("hex"),
  ui_sha256: (await import("node:crypto")).createHash("sha256").update(fs.readFileSync(UI)).digest("hex"),
  layer: "HOST SIMULATION ONLY - no USB enumeration, no radio, no phone OS, no vehicle; simulated ECUs from host/sim_car.c" };
try {
  await cryptoParity(browser);
  meta.usb = await scenario(browser, "USB-only (link B stand-in)", "usb", {});
  meta.wifi = await scenario(browser, "Wi-Fi-only (link A stand-in, phone viewport)", "wifi", { viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true });
  await independence(browser);
  await groundWarning(browser);
  await vehicleScenario(browser);
} catch (e) {
  check("harness exception", false, String(e && e.stack || e));
} finally {
  await browser.close();
}
fs.writeFileSync(path.join(OUT, "result.json"), JSON.stringify({ meta, pass: failed === 0, failed, results }, null, 1));
console.log(`${failed === 0 ? "PASS" : "FAIL"} e2e ${results.length - failed}/${results.length} -> ${path.relative(process.cwd(), OUT)}`);
process.exit(failed === 0 ? 0 : 1);
