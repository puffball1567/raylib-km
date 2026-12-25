// Runs a raylib-km program in a browser.
//
// The program, built by keika for js/wasm, imports its raylib functions from
// the module raylib_km. This loader provides them by calling raylib-km.wasm,
// raylib and the checked shim built with Emscripten by scripts/build_web.sh.
// The two modules have separate memories: text and arrays are copied into
// raylib's memory for a call, and results are copied back into the program's
// memory. The program's code checks the status each function returns.
//
// Usage, with wasm_exec.js from the Go toolchain that built the program
// loaded first:
//
//   import createRaylib from "./raylib-km.mjs";
//   import { run } from "./loader.js";
//   await run({
//     program: "app.wasm",
//     canvas: document.querySelector("canvas"),
//     createRaylib,
//     files: ["assets/player.png"],
//     saves: ["save.txt"],
//   });
//
// files lists the files the program reads. Each is downloaded from its path
// relative to the page before the program starts, and has the same path in the
// program. An object maps paths in the program to URLs instead.
//
// saves lists files the program writes and reads again when it is next
// opened, such as a saved game. They are kept in the browser's local storage
// for the page: each is restored before the program starts, and stored again
// after each call to a raylib function that writes files, such as
// saveFileText.

import { RESULT_BUFFER, signatures } from "./signatures.js";

// Downloads the files into raylib's in-memory file system.
async function loadFiles(raylib, files) {
  const entries = Array.isArray(files)
    ? files.map((path) => [path, path.split("/").map(encodeURIComponent).join("/")])
    : Object.entries(files);
  await Promise.all(entries.map(async ([path, url]) => {
    const response = await fetch(url);
    if (!response.ok) {
      throw new Error("raylib-km: " + url + " could not be downloaded: HTTP status " + response.status);
    }
    const data = new Uint8Array(await response.arrayBuffer());
    const slash = path.lastIndexOf("/");
    if (slash > 0) {
      raylib.FS.mkdirTree(path.slice(0, slash));
    }
    raylib.FS.writeFile(path, data);
  }));
}

// The raylib functions that write files.
const WRITERS = new Set([
  "SaveFileData", "SaveFileText", "FileRename", "ExportDataAsCode", "ExportAutomationEventList",
  "ExportImage", "ExportImageAsCode", "ExportFontAsCode", "ExportMesh", "ExportMeshAsCode",
  "ExportWave", "ExportWaveAsCode",
]);

// The local storage key of a saved file, separate for each page.
function storageKey(path) {
  return "raylib-km:" + location.pathname + ":" + path;
}

// Writes the stored files into raylib's in-memory file system.
function restoreSaves(raylib, saves) {
  for (const path of saves) {
    let text = null;
    try {
      text = localStorage.getItem(storageKey(path));
    } catch (error) {
      console.warn("raylib-km: local storage is not available", error);
      return;
    }
    if (text === null) {
      continue;
    }
    const data = Uint8Array.from(atob(text), (character) => character.charCodeAt(0));
    const slash = path.lastIndexOf("/");
    if (slash > 0) {
      raylib.FS.mkdirTree(path.slice(0, slash));
    }
    raylib.FS.writeFile(path, data);
  }
}

// Stores the files that exist, and forgets those that do not.
function storeSaves(raylib, saves) {
  for (const path of saves) {
    try {
      if (!raylib.FS.analyzePath(path).exists) {
        localStorage.removeItem(storageKey(path));
        continue;
      }
      const data = raylib.FS.readFile(path);
      let text = "";
      for (let i = 0; i < data.length; i += 0x8000) {
        text += String.fromCharCode(...data.subarray(i, i + 0x8000));
      }
      localStorage.setItem(storageKey(path), btoa(text));
    } catch (error) {
      console.warn("raylib-km: " + path + " could not be stored", error);
    }
  }
}

export async function run({ program, canvas, createRaylib, files = [], saves = [] }) {
  // raylib finds the canvas by its id.
  if (canvas.id === "") {
    canvas.id = "raylib-km-canvas";
  }
  const raylib = await createRaylib({ canvas });
  await loadFiles(raylib, files);
  restoreSaves(raylib, saves);
  // The shim accepts calls only from the thread it is bound to. A browser
  // program has one thread.
  raylib._rkm_thread_bind();
  raylib._rkm_files_install();
  const result = raylib._malloc(RESULT_BUFFER);
  if (result === 0) {
    throw new Error("raylib-km: the result buffer could not be allocated");
  }

  let memory = null;
  // Views are created for each call: either memory can grow and replace its
  // buffer.
  const programBytes = (offset, length) => new Uint8Array(memory.buffer, offset >>> 0, length >>> 0);

  const bind = (name, signature) => {
    const call = raylib["_rkmw_" + name];
    if (typeof call !== "function") {
      throw new Error("raylib-km: raylib-km.wasm does not export " + name);
    }
    if (WRITERS.has(name) && saves.length > 0) {
      const write = bindCall(name, signature, call);
      return (...args) => {
        const status = write(...args);
        storeSaves(raylib, saves);
        return status;
      };
    }
    return bindCall(name, signature, call);
  };

  const bindCall = (name, signature, call) => {
    if (!/[^n]/.test(signature)) {
      return call;
    }
    return (...args) => {
      const values = [];
      const copies = [];
      let target = -1;
      let next = 0;
      try {
        for (const letter of signature) {
          if (letter === "n") {
            values.push(args[next++]);
          } else if (letter === "r") {
            target = args[next++];
            values.push(result);
          } else {
            const offset = args[next++];
            const size = args[next++] >>> 0;
            const isText = letter === "s";
            let copy = 0;
            if (isText || size > 0) {
              copy = raylib._malloc(isText ? size + 1 : size);
              if (copy === 0) {
                throw new Error("raylib-km: " + name + ": an argument could not be copied to raylib");
              }
              copies.push(copy);
              raylib.HEAPU8.set(programBytes(offset, size), copy);
            }
            values.push(copy);
            if (isText) {
              raylib.HEAPU8[copy + size] = 0;
            } else {
              values.push(size);
            }
          }
        }
        const status = call(...values);
        if (target !== -1 && status === 0) {
          programBytes(target, RESULT_BUFFER).set(raylib.HEAPU8.subarray(result, result + RESULT_BUFFER));
        }
        return status;
      } finally {
        for (const copy of copies) {
          raylib._free(copy);
        }
      }
    };
  };

  const imports = {};
  for (const [name, signature] of Object.entries(signatures)) {
    imports[name] = bind(name, signature);
  }
  // Copies the text or array result of the last call to the program, which has
  // allocated memory of its size, and releases it.
  imports.TakeResult = (target, size) => {
    const data = raylib._rkmw_held_data();
    if (size !== 0) {
      programBytes(target, size).set(raylib.HEAPU8.subarray(data, data + (size >>> 0)));
    }
    raylib._rkmw_held_release();
  };

  const go = new Go();
  go.importObject.raylib_km = imports;
  const { instance } = await WebAssembly.instantiateStreaming(fetch(program), go.importObject);
  memory = instance.exports.mem;
  return go.run(instance);
}
