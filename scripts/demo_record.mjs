// Records a browser demo built by scripts/web_demos.sh while it is played by
// a scripted sequence of inputs, for scripts/demo_gifs.sh. Serves the demos'
// directory, opens the demo's page in headless Chrome, sends the inputs, and
// records the canvas with the browser's MediaRecorder.
//
// Usage: node scripts/demo_record.mjs <play-directory> <demo> <inputs.json> <output.webm>
//
// inputs.json is a list of steps, each run after the previous one:
//   ["wait", ms]                  let the game run
//   ["down", key] / ["up", key]   press or release a key, by its DOM key name,
//                                 such as "ArrowLeft", " " or "a"
//   ["tap", key]                  press a key for 120 ms, as a person does; a
//                                 shorter press can fall between two frames
//   ["click", x, y, button?]      click at x, y in the game's window; button is
//                                 "left" (default) or "right"
//   ["move", x, y]                move the mouse to x, y in the game's window
// Recording starts when the page has loaded and stops after the last step.
// Chrome is found as in web_browser.mjs.

import { spawn } from "node:child_process";
import fs from "node:fs";
import http from "node:http";
import os from "node:os";
import path from "node:path";

const [playText, demo, inputsFile, output] = process.argv.slice(2);
if (!playText || !demo || !inputsFile || !output) {
  console.error("usage: node scripts/demo_record.mjs <play-directory> <demo> <inputs.json> <output.webm>");
  process.exit(2);
}
const play = path.resolve(playText);
const steps = JSON.parse(fs.readFileSync(inputsFile, "utf8"));

const types = { ".html": "text/html", ".js": "text/javascript", ".mjs": "text/javascript", ".wasm": "application/wasm" };
const server = http.createServer((request, response) => {
  let file = path.join(play, path.normalize(decodeURIComponent(new URL(request.url, "http://localhost").pathname)));
  if (fs.existsSync(file) && fs.statSync(file).isDirectory()) {
    file = path.join(file, "index.html");
  }
  if (!file.startsWith(play) || !fs.existsSync(file)) {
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
  "--no-first-run", "--no-default-browser-check", "--window-size=1000,700", "about:blank",
], { stdio: "ignore" });
const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

// DOM key names to the codes raylib's browser platform reads.
function keyEvent(key) {
  const named = {
    ArrowLeft: ["ArrowLeft", 37], ArrowUp: ["ArrowUp", 38], ArrowRight: ["ArrowRight", 39], ArrowDown: ["ArrowDown", 40],
    " ": ["Space", 32], Enter: ["Enter", 13], Escape: ["Escape", 27], Shift: ["ShiftLeft", 16], Tab: ["Tab", 9],
  };
  if (named[key]) {
    const [code, keyCode] = named[key];
    return { key, code, windowsVirtualKeyCode: keyCode, nativeVirtualKeyCode: keyCode };
  }
  const upper = key.toUpperCase();
  const code = /[0-9]/.test(key) ? `Digit${key}` : `Key${upper}`;
  return { key, code, text: key, windowsVirtualKeyCode: upper.charCodeAt(0), nativeVirtualKeyCode: upper.charCodeAt(0) };
}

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
  const send = (method, params = {}) => new Promise((resolve, reject) => {
    const id = ++nextId;
    pending.set(id, (message) => (message.error ? reject(new Error(message.error.message)) : resolve(message.result)));
    socket.send(JSON.stringify({ id, method, params }));
  });
  let failure = "";
  socket.onmessage = (event) => {
    const message = JSON.parse(event.data);
    if (message.id && pending.has(message.id)) {
      pending.get(message.id)(message);
      pending.delete(message.id);
    } else if (message.method === "Runtime.exceptionThrown") {
      const details = message.params.exceptionDetails;
      failure = details.exception?.description ?? details.text;
    } else if (message.method === "Runtime.consoleAPICalled") {
      const text = message.params.args.map((arg) => arg.value ?? "").join(" ");
      if (/^exit code: [1-9]/.test(text) || text.startsWith("RaylibError")) {
        failure = text;
      }
    }
  };
  const evaluate = async (expression) => {
    const result = await send("Runtime.evaluate", { expression, awaitPromise: true, returnByValue: true });
    if (result.exceptionDetails) {
      throw new Error(result.exceptionDetails.exception?.description ?? result.exceptionDetails.text);
    }
    return result.result.value;
  };

  await send("Runtime.enable");
  await send("Page.enable");
  await send("Page.navigate", { url: `http://127.0.0.1:${server.address().port}/${demo}/` });
  // The game has started when raylib has sized the canvas; a new canvas is
  // 300 pixels wide.
  for (let i = 0; i < 100 && !(await evaluate("document.querySelector('canvas').width > 300")); i++) {
    await sleep(100);
  }
  await sleep(500);
  await evaluate(`(() => {
    const recorder = new MediaRecorder(document.querySelector("canvas").captureStream(30), { mimeType: "video/webm" });
    const chunks = [];
    recorder.ondataavailable = (event) => chunks.push(event.data);
    window.demoRecording = new Promise((resolve) => {
      recorder.onstop = async () => {
        const bytes = new Uint8Array(await new Blob(chunks).arrayBuffer());
        let text = "";
        for (let i = 0; i < bytes.length; i += 0x8000) {
          text += String.fromCharCode(...bytes.subarray(i, i + 0x8000));
        }
        resolve(btoa(text));
      };
    });
    window.demoRecorder = recorder;
    recorder.start();
  })()`);

  // Game coordinates to page coordinates: the page scales the canvas to fit.
  const box = await evaluate(`(() => {
    const canvas = document.querySelector("canvas");
    const r = canvas.getBoundingClientRect();
    return { x: r.x, y: r.y, scaleX: r.width / canvas.width, scaleY: r.height / canvas.height };
  })()`);
  const point = (x, y) => ({ x: box.x + x * box.scaleX, y: box.y + y * box.scaleY });

  for (const [kind, ...args] of steps) {
    if (kind === "wait") {
      await sleep(args[0]);
    } else if (kind === "down" || kind === "up") {
      await send("Input.dispatchKeyEvent", { type: kind === "down" ? "keyDown" : "keyUp", ...keyEvent(args[0]) });
    } else if (kind === "tap") {
      await send("Input.dispatchKeyEvent", { type: "keyDown", ...keyEvent(args[0]) });
      await sleep(120);
      await send("Input.dispatchKeyEvent", { type: "keyUp", ...keyEvent(args[0]) });
    } else if (kind === "move") {
      await send("Input.dispatchMouseEvent", { type: "mouseMoved", ...point(args[0], args[1]) });
    } else if (kind === "click") {
      const [gameX, gameY, button = "left"] = args;
      const { x, y } = point(gameX, gameY);
      await send("Input.dispatchMouseEvent", { type: "mouseMoved", x, y });
      await send("Input.dispatchMouseEvent", { type: "mousePressed", x, y, button, clickCount: 1 });
      await sleep(120);
      await send("Input.dispatchMouseEvent", { type: "mouseReleased", x, y, button, clickCount: 1 });
    } else {
      throw new Error(`unknown step ${kind}`);
    }
  }

  const video = await evaluate("(window.demoRecorder.stop(), window.demoRecording)");
  fs.writeFileSync(output, Buffer.from(video, "base64"));
  if (failure) {
    console.error(`demo_record.mjs: ${demo}: ${failure}`);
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
