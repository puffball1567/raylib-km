// Serves a directory and opens its index.html in headless Chrome, printing
// the page's console output to stdout until a line equal to the stop line.
// Used by scripts/test_web.sh.
//
// Usage: node scripts/web_browser.mjs <directory> <stop-line> <timeout-seconds> [screenshot.png]
//
// Chrome is taken from $CHROME, or found on PATH as google-chrome, chromium or
// chromium-browser. WebGL uses SwiftShader, Chrome's software renderer. The
// exit status is 1 when the page throws or the stop line does not appear.

import { spawn } from "node:child_process";
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";

const [directory, stopLine, timeoutText, screenshot] = process.argv.slice(2);
if (!directory || !stopLine || !timeoutText) {
  console.error("usage: node scripts/web_browser.mjs <directory> <stop-line> <timeout-seconds> [screenshot.png]");
  process.exit(2);
}

const types = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".wasm": "application/wasm" };
const server = http.createServer((request, response) => {
  const name = path.normalize(decodeURIComponent(new URL(request.url, "http://localhost").pathname)).replace(/^\/+/, "");
  const file = path.join(directory, name === "" ? "index.html" : name);
  if (!file.startsWith(path.resolve(directory)) || !fs.existsSync(file)) {
    response.writeHead(404).end();
    return;
  }
  response.writeHead(200, { "content-type": types[path.extname(file)] ?? "application/octet-stream" });
  fs.createReadStream(file).pipe(response);
});
await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));
const url = `http://127.0.0.1:${server.address().port}/`;

function findChrome() {
  if (process.env.CHROME) {
    return process.env.CHROME;
  }
  for (const name of ["google-chrome", "chromium", "chromium-browser"]) {
    for (const dir of (process.env.PATH ?? "").split(path.delimiter)) {
      if (fs.existsSync(path.join(dir, name))) {
        return path.join(dir, name);
      }
    }
  }
  throw new Error("no Chrome found; set CHROME");
}

const profile = fs.mkdtempSync(path.join(os.tmpdir(), "raylib-km-chrome-"));
const chrome = spawn(findChrome(), [
  "--headless=new", "--remote-debugging-port=0", `--user-data-dir=${profile}`,
  "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--mute-audio", "--autoplay-policy=no-user-gesture-required",
  "--no-first-run", "--no-default-browser-check", "--window-size=820,520", "about:blank",
], { stdio: "ignore" });

let status = 1;
let finished;
const done = new Promise((resolve) => { finished = resolve; });
const timer = setTimeout(() => {
  console.error(`web_browser.mjs: "${stopLine}" did not appear within ${timeoutText} seconds`);
  finished();
}, Number(timeoutText) * 1000);

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

try {
  // Chrome writes its debugging port to DevToolsActivePort in the profile.
  const portFile = path.join(profile, "DevToolsActivePort");
  for (let i = 0; i < 100 && !fs.existsSync(portFile); i++) {
    await sleep(100);
  }
  const port = fs.readFileSync(portFile, "utf8").split("\n")[0];
  const targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
  const page = targets.find((target) => target.type === "page");
  const socket = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((resolve) => { socket.onopen = resolve; });
  let nextId = 0;
  const pending = new Map();
  const send = (method, params = {}) => new Promise((resolve) => {
    const id = ++nextId;
    pending.set(id, resolve);
    socket.send(JSON.stringify({ id, method, params }));
  });
  socket.onmessage = async (event) => {
    const message = JSON.parse(event.data);
    if (message.id && pending.has(message.id)) {
      pending.get(message.id)(message.result);
      pending.delete(message.id);
    } else if (message.method === "Runtime.consoleAPICalled") {
      const text = message.params.args.map((arg) => arg.value ?? arg.description ?? "").join(" ");
      console.log(text);
      if (/^exit code: [1-9]/.test(text)) {
        // wasm_exec.js prints the exit status of a program that fails.
        finished();
      } else if (text === stopLine) {
        status = 0;
        if (screenshot) {
          await sleep(500);
          const shot = await send("Page.captureScreenshot", { format: "png" });
          fs.writeFileSync(screenshot, Buffer.from(shot.data, "base64"));
        }
        finished();
      }
    } else if (message.method === "Runtime.exceptionThrown") {
      const details = message.params.exceptionDetails;
      const description = details.exception?.description ?? details.text;
      // miniaudio closes its AudioContext without waiting for the promise of
      // suspend(), which the browser then rejects; see docs/known-issues.md.
      if (description.includes("AudioContext is closed")) {
        return;
      }
      console.error("exception:", description);
      status = 1;
      finished();
    }
  };
  await send("Runtime.enable");
  await send("Page.enable");
  await send("Page.navigate", { url });
  await done;
} finally {
  clearTimeout(timer);
  chrome.kill();
  server.close();
  await sleep(200);
  fs.rmSync(profile, { recursive: true, force: true });
}
process.exit(status);
