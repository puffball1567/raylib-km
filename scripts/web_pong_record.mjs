// Records the documentation site's Pong page while its game is started and
// played, for scripts/web_pong_gif.sh. Serves the built site, opens the
// page in headless Chrome, clicks the Play button and holds the arrow keys,
// taking screenshots throughout.
//
// Usage: node scripts/web_pong_record.mjs <site-directory> <frame-directory>
//
// Writes the screenshots to the frame directory, with list.txt, an ffmpeg
// concat list giving each frame the time it was shown, and crop.txt, the
// ffmpeg crop of the page's heading, text and game. Chrome is found as in web_browser.mjs.

import { spawn } from "node:child_process";
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";

const [siteText, frameDirectory] = process.argv.slice(2);
if (!siteText || !frameDirectory) {
  console.error("usage: node scripts/web_pong_record.mjs <site-directory> <frame-directory>");
  process.exit(2);
}
const site = path.resolve(siteText);
const base = "/raylib-km/";

// Serves the site as GitHub Pages does: under the base path, with clean URLs.
const types = {
  ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".css": "text/css",
  ".wasm": "application/wasm", ".gif": "image/gif", ".png": "image/png", ".svg": "image/svg+xml",
  ".json": "application/json", ".woff2": "font/woff2",
};
const server = http.createServer((request, response) => {
  const pathname = decodeURIComponent(new URL(request.url, "http://localhost").pathname);
  let file = pathname.startsWith(base) ? path.join(site, path.normalize(pathname.slice(base.length))) : "";
  if (file && fs.existsSync(file) && fs.statSync(file).isDirectory()) {
    file = path.join(file, "index.html");
  } else if (file && !fs.existsSync(file) && fs.existsSync(`${file}.html`)) {
    file = `${file}.html`;
  }
  if (!file.startsWith(site) || !fs.existsSync(file)) {
    response.writeHead(404).end();
    return;
  }
  response.writeHead(200, { "content-type": types[path.extname(file)] ?? "application/octet-stream" });
  fs.createReadStream(file).pipe(response);
});
await new Promise((resolve) => server.listen(0, "127.0.0.1", resolve));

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
  "--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--mute-audio",
  "--no-first-run", "--no-default-browser-check", "--window-size=1280,900", "about:blank",
], { stdio: "ignore" });
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

let status = 1;
try {
  const portFile = path.join(profile, "DevToolsActivePort");
  for (let i = 0; i < 100 && !fs.existsSync(portFile); i++) {
    await sleep(100);
  }
  const port = fs.readFileSync(portFile, "utf8").split("\n")[0];
  const targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
  const socket = new WebSocket(targets.find((target) => target.type === "page").webSocketDebuggerUrl);
  await new Promise((resolve) => { socket.onopen = resolve; });
  let nextId = 0;
  const pending = new Map();
  const send = (method, params = {}) => new Promise((resolve) => {
    const id = ++nextId;
    pending.set(id, resolve);
    socket.send(JSON.stringify({ id, method, params }));
  });
  let failure = "";
  socket.onmessage = (event) => {
    const message = JSON.parse(event.data);
    if (message.id && pending.has(message.id)) {
      pending.get(message.id)(message.result);
      pending.delete(message.id);
    } else if (message.method === "Runtime.exceptionThrown") {
      const details = message.params.exceptionDetails;
      failure = details.exception?.description ?? details.text;
    }
  };
  const evaluate = async (expression) => (await send("Runtime.evaluate", { expression, returnByValue: true })).result.value;

  await send("Runtime.enable");
  await send("Page.enable");
  await send("Page.navigate", { url: `http://127.0.0.1:${server.address().port}${base}demos/pong` });
  await sleep(2500);
  await evaluate("document.querySelector('.demo-start').scrollIntoView({ block: 'center' })");
  await sleep(500);

  // From the page's heading to the line below the game.
  const area = await evaluate(`(() => {
    const top = document.querySelector('.vp-doc h1').getBoundingClientRect();
    const game = document.querySelector('.demo-player').getBoundingClientRect();
    const scale = devicePixelRatio;
    const even = (value) => 2 * Math.round(value * scale / 2);
    return { x: even(game.x - 16), y: even(top.y - 12), width: even(game.width + 32), height: even(game.bottom + 44 - (top.y - 12)),
      button: [game.x + game.width / 2, game.y + game.height / 2] };
  })()`);
  fs.writeFileSync(path.join(frameDirectory, "crop.txt"), `crop=${area.width}:${area.height}:${area.x}:${area.y}\n`);

  const start = Date.now();
  const frames = [];
  let recording = true;
  const recorder = (async () => {
    while (recording) {
      const shot = await send("Page.captureScreenshot", { format: "jpeg", quality: 90 });
      const file = path.join(frameDirectory, `frame-${String(frames.length).padStart(4, "0")}.jpg`);
      fs.writeFileSync(file, Buffer.from(shot.data, "base64"));
      frames.push([file, Date.now() - start]);
      await sleep(20);
    }
  })();

  const [x, y] = area.button;
  await sleep(1500);
  await send("Input.dispatchMouseEvent", { type: "mouseMoved", x, y });
  await sleep(600);
  for (const type of ["mousePressed", "mouseReleased"]) {
    await send("Input.dispatchMouseEvent", { type, x, y, button: "left", clickCount: 1 });
  }
  await sleep(3500);
  // A held key repeats, as on a real keyboard.
  const hold = async (key, keyCode, ms) => {
    const end = Date.now() + ms;
    while (Date.now() < end) {
      await send("Input.dispatchKeyEvent", { type: "keyDown", key, code: key, windowsVirtualKeyCode: keyCode });
      await sleep(30);
    }
    await send("Input.dispatchKeyEvent", { type: "keyUp", key, code: key, windowsVirtualKeyCode: keyCode });
  };
  await hold("ArrowUp", 38, 900);
  await sleep(400);
  await hold("ArrowDown", 40, 1500);
  await sleep(400);
  await hold("ArrowUp", 38, 700);
  await sleep(1500);
  recording = false;
  await recorder;

  const lines = [];
  frames.forEach(([file, time], i) => {
    const next = i + 1 < frames.length ? frames[i + 1][1] : time + 100;
    lines.push(`file '${file}'`, `duration ${(next - time) / 1000}`);
  });
  // The concat demuxer uses the last file's duration only when it is repeated.
  lines.push(`file '${frames.at(-1)[0]}'`);
  fs.writeFileSync(path.join(frameDirectory, "list.txt"), `${lines.join("\n")}\n`);
  if (failure) {
    console.error(`web_pong_record.mjs: the page threw: ${failure}`);
  } else {
    status = 0;
  }
} finally {
  chrome.kill();
  server.close();
  await sleep(200);
  fs.rmSync(profile, { recursive: true, force: true });
}
process.exit(status);
