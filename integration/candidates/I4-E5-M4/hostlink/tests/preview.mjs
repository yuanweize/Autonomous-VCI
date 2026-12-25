// Browser integration of the host-only preview. No hardware connected.
// Run after host/build.sh: node tests/preview.mjs --chrome /path/to/chromium [--captures /path/to/simulator]
import { spawn } from "node:child_process";
import { createRequire } from "node:module";
import fs from "node:fs";
import path from "node:path";
import os from "node:os";
import { fileURLToPath } from "node:url";
import assert from "node:assert/strict";
const require=createRequire(import.meta.url), {chromium}=require("playwright-core");
const root=path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const flag=(name)=>process.argv.includes(name)?process.argv[process.argv.indexOf(name)+1]:null;
const capture=flag("--captures");
const base=23000+Math.floor(Math.random()*8000);
const temp=fs.mkdtempSync(path.join(os.tmpdir(),"vci-preview-"));
const children=[];
let checks=0;
const pass=(name,value)=>{assert.ok(value,name);checks++;console.log("PASS",name)};
async function start(port,link,extra=[]){
 const child=spawn(path.join(root,"build/vl_hostd"),["--state",path.join(temp,String(port)+".bin"),"--ui",path.join(root,"ui/host-preview.html"),"--"+link,String(port),...extra],{stdio:["ignore","pipe","pipe"]});children.push(child);
 child.stderr.on("data",d=>process.stderr.write(d));
 return new Promise((resolve,reject)=>{let buf="";const timer=setTimeout(()=>reject(new Error("host startup timeout")),10000);child.stdout.on("data",d=>{buf+=d;const m=buf.match(/READY usb=\d+ wifi=\d+ pin=(\d{8})/);if(m){clearTimeout(timer);resolve(m[1])}});child.on("exit",c=>{clearTimeout(timer);reject(new Error("simulator exit "+c))});});
}
async function waitState(page,state){await page.waitForFunction(s=>document.body.dataset.state===s,state,{timeout:10000});}
async function shown(page,id,re){await page.waitForFunction(({id,re})=>new RegExp(re).test(document.getElementById(id).textContent),{id,re:re.source},{timeout:12000});}
async function pair(page,port,pin){await page.goto("http://127.0.0.1:"+port+"/");await waitState(page,"unpaired");await page.fill("#pin",pin);await page.fill("#label","preview-test");await page.click("#pairbtn");await waitState(page,"online")}
async function save(page,locale,name,fullPage=true){if(!capture)return;const d=path.join(capture,locale);fs.mkdirSync(d,{recursive:true});await page.screenshot({path:path.join(d,name+".png"),fullPage,animations:"disabled"})}
const browser=await chromium.launch({executablePath:flag("--chrome")||"/usr/bin/chromium",headless:true,args:["--no-sandbox","--disable-dev-shm-usage"]});
try{
 const pin=await start(base,"usb",["--car","bmw","--adapter","bmw_f","--accept","2"]);
 const mobilePin=await start(base+1,"wifi",["--car","obd","--adapter","obd2","--accept","0"]);
 for(const locale of ["en","zh-CN"]){
  const ctx=await browser.newContext({locale:locale==="en"?"en-US":"zh-CN",viewport:{width:1440,height:1040},deviceScaleFactor:1});
  const page=await ctx.newPage();const errors=[];page.on("pageerror",e=>errors.push(String(e)));
  await pair(page,base,pin);
  pass(locale+" browser language default",await page.locator("html").getAttribute("lang")===locale);
  pass(locale+" host simulation is visible",await page.locator(".provenance").isVisible());
  await shown(page,"vaccept",locale==="en"?/Transport validated/:/通信已验证/);
  pass(locale+" status translated",(await page.locator("#conn").textContent()).includes(locale==="en"?"Connected":"已连接"));
  await shown(page,"vprofile",/BMW F\/G/);
  pass(locale+" accepted profile shown",/BMW F\/G/.test(await page.locator("#vprofile").textContent()));
  pass(locale+" guide collapsed by default",await page.locator("#comparison-guide details").evaluate(el=>!el.open));
  await page.locator("#comparison-guide summary").click();
  pass(locale+" engineering comparison is localized",(await page.locator("#comparison-guide summary").textContent()).includes(locale==="en"?"Engineering features":"工程能力"));
  pass(locale+" comparison cards present",await page.locator("#comparison-guide article").count()===4);
  pass(locale+" correct comparison doc link",(await page.locator(".en-compare").getAttribute("href")).endsWith(locale==="en"?"COMPARISON.md":"COMPARISON.zh-CN.md"));
  if(capture){const d=path.join(capture,locale);fs.mkdirSync(d,{recursive:true});await page.locator("#comparison-guide").screenshot({path:path.join(d,"desktop-comparison.png"),animations:"disabled"})}
  await page.locator("#comparison-guide summary").click();
  await save(page,locale,"desktop-overview");
  // Language change must preserve current simulated pairing and session identity.
  const before=await page.evaluate(()=>localStorage.getItem(Object.keys(localStorage).find(k=>k.startsWith("vci-token:"))));
  const other=locale==="en"?"zh-CN":"en";
  await page.selectOption("#language",other);
  await shown(page,"vaccept",other==="en"?/Transport validated/:/通信已验证/);
  pass(locale+" explicit switch translates dynamic state",await page.locator("html").getAttribute("lang")===other);
  await page.reload();await waitState(page,"online");
  pass(locale+" selection persists after reload",await page.locator("html").getAttribute("lang")===other);
  pass(locale+" pairing preserved",before===await page.evaluate(()=>localStorage.getItem(Object.keys(localStorage).find(k=>k.startsWith("vci-token:")))));
  await page.selectOption("#language","auto");await shown(page,"vaccept",locale==="en"?/Transport validated/:/通信已验证/);
  pass(locale+" Auto restores locale",await page.locator("html").getAttribute("lang")===locale);
  await page.locator('[data-mode="diag"]').click();await page.locator("#diagbox").waitFor();
  await page.locator('[data-job="dtc"]').click();await shown(page,"jobstate",locale==="en"?/done.*fault codes 2/:/done.*故障码 2/);
  pass(locale+" actual simulated diagnostic response",/801C20\/2F/.test(await page.locator("#jobres").textContent()));
  // No screenshot manipulation or injected banners; capture actual application output.
  if(capture){
    // Let polling settle, then capture the completed diagnostic result rather than a transient queued/running state.
    await page.waitForTimeout(1300);
    await shown(page,"jobstate",locale==="en"?/done.*fault codes 2/:/done.*故障码 2/);
    await page.waitForFunction(()=>/801C20\/2F/.test(document.getElementById("jobres").textContent));
  }
  await save(page,locale,"desktop-diagnostics");
  await page.locator("#stopbtn").click();await shown(page,"vehicle",locale==="en"?/TX gated/:/发送已闸断/);
  pass(locale+" stop returns to gated state",true);
  pass(locale+" no script errors",errors.length===0);
  await ctx.close();
  const mc=await browser.newContext({locale:locale==="en"?"en-US":"zh-CN",viewport:{width:390,height:844},deviceScaleFactor:1,isMobile:true,hasTouch:true});
  const mp=await mc.newPage();await pair(mp,base+1,mobilePin);
  pass(locale+" Wi-Fi phone viewport uses locale",await mp.locator("html").getAttribute("lang")===locale);
  pass(locale+" new unit modes disabled",await mp.locator("#modes button").count()>0&&await mp.locator("#modes button:enabled").count()===0);
  pass(locale+" no horizontal overflow",await mp.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth));
  pass(locale+" mobile button touch targets",await mp.locator("#modes button").evaluateAll(bs=>bs.every(b=>b.getBoundingClientRect().height>=44)));
  await mp.locator("#comparison-guide summary").click();
  pass(locale+" expanded guide has no mobile overflow",await mp.evaluate(()=>document.documentElement.scrollWidth<=window.innerWidth));
  pass(locale+" comparison guide touch target",await mp.locator("#comparison-guide summary").evaluate(e=>e.getBoundingClientRect().height>=44));
  await mp.locator("#comparison-guide summary").click();
  await save(mp,locale,"mobile-overview");
  await mc.close();
 }
 // unsupported browser language with no English/Chinese preference falls back to English
 const fallback=await browser.newContext({locale:"cs-CZ"});
 const pg=await fallback.newPage();await pg.goto("http://127.0.0.1:"+base+"/");await waitState(pg,"unpaired");
 pass("unsupported browser locale falls back to English",await pg.locator("html").getAttribute("lang")==="en");
 await fallback.close();
 console.log("PASS host-preview",checks,"checks · browser",browser.version());
}finally{await browser.close();children.forEach(p=>p.kill("SIGKILL"));fs.rmSync(temp,{recursive:true,force:true})}
