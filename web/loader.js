// Runs a raylib-km program in a browser.
//
// The program, built by keika for js/wasm, imports its raylib functions from
// the module raylib_km. This loader provides them by calling raylib-km.wasm,
// raylib and the checked shim built with Emscripten by scripts/build_web.sh.
// The two modules have separate memories: text arguments are copied into
// raylib's memory, and results are copied back into the program's result
// buffer. The program's code checks the status each function returns.
//
// Usage, with wasm_exec.js from the Go toolchain that built the program
// loaded first:
//
//   import createRaylib from "./raylib-km.mjs";
//   import { run } from "./loader.js";
//   await run({ program: "app.wasm", canvas: document.querySelector("canvas"), createRaylib });

import { RESULT_BUFFER, signatures } from "./signatures.js";

// Functions written by hand in the program's browser branch, with their shim
// symbols. Their parameters need no conversion, so the shim is called directly.
const handwritten = {
  InitWindow: { symbol: "_rkm_InitWindow", signature: "nns" },
};

export async function run({ program, canvas, createRaylib }) {
  const raylib = await createRaylib({ canvas });
  // The shim accepts calls only from the thread it is bound to. A browser
  // program has one thread.
  raylib._rkm_thread_bind();
  const result = raylib._malloc(RESULT_BUFFER);
  if (result === 0) {
    throw new Error("raylib-km: the result buffer could not be allocated");
  }

  let memory = null;
  // Views are created for each call: either memory can grow and replace its
  // buffer.
  const programBytes = (offset, length) => new Uint8Array(memory.buffer, offset >>> 0, length);

  const bind = (symbol, signature) => {
    const call = raylib[symbol];
    if (typeof call !== "function") {
      throw new Error("raylib-km: raylib-km.wasm does not export " + symbol);
    }
    return (...args) => {
      const values = [];
      const texts = [];
      let target = -1;
      let next = 0;
      try {
        for (const letter of signature) {
          if (letter === "n") {
            values.push(args[next++]);
          } else if (letter === "s") {
            const offset = args[next++];
            const length = args[next++];
            const text = raylib._malloc(length + 1);
            if (text === 0) {
              throw new Error("raylib-km: text could not be copied to raylib");
            }
            texts.push(text);
            raylib.HEAPU8.set(programBytes(offset, length), text);
            raylib.HEAPU8[text + length] = 0;
            values.push(text);
          } else {
            target = args[next++];
            values.push(result);
          }
        }
        const status = call(...values);
        if (target !== -1 && status === 0) {
          programBytes(target, RESULT_BUFFER).set(raylib.HEAPU8.subarray(result, result + RESULT_BUFFER));
        }
        return status;
      } finally {
        for (const text of texts) {
          raylib._free(text);
        }
      }
    };
  };

  const imports = {};
  for (const [name, signature] of Object.entries(signatures)) {
    imports[name] = bind("_rkmw_" + name, signature);
  }
  for (const [name, { symbol, signature }] of Object.entries(handwritten)) {
    imports[name] = bind(symbol, signature);
  }

  const go = new Go();
  go.importObject.raylib_km = imports;
  const { instance } = await WebAssembly.instantiateStreaming(fetch(program), go.importObject);
  memory = instance.exports.mem;
  return go.run(instance);
}
