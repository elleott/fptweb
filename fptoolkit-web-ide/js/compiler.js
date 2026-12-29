// The in-browser C compiler.  Emception = clang + wasm-ld + Emscripten, all compiled to WebAssembly.
// SDL3 for the browser is already built (sdl3-web/sdl3-sysroot.pack) and gets linked into every program.
import { EmceptionClient } from "./emception-client.js";

const WORKER = "emception/emception.worker.bundle.worker.js";
const SYSROOT_PACK = "sdl3-web/sdl3-sysroot.pack";
const LIB_FILE = "FPToolkit_sdl3.c";

export function formatBytes(n) {
  if (n >= 1048576) return (n / 1048576).toFixed(n >= 10485760 ? 0 : 1) + " MB";
  return Math.max(1, Math.round(n / 1024)) + " KB";
}

// Splits clang's text output into diagnostics  (file:line:col: severity: message, then the source line and caret).
export function parseDiagnostics(text) {
  const header = /^(.+?):(\d+):(\d+): (fatal error|error|warning|note): (.*)$/;
  const diags = [], other = [], items = [];       // items : diagnostics and plain lines, in the original order
  let cur = null;
  for (const raw of text.replace(/\x1b\[[0-9;]*m/g, "").replace(/(generated\.)(emcc:)/g, "$1\n$2").split("\n")) {
    const line = raw.replace(/\r$/, "").replace(/\x1b\[[0-9;]*m/g, "");     // no color codes
    if (/^(shared|cache|emcc):INFO/.test(line) || /^\d+ (errors?|warnings?)( and \d+ (errors?|warnings?))? generated\.?$/.test(line)) continue;
    const m = line.match(header);
    if (m) {
      cur = { file: m[1].replace(/^\/working\//, ""), line: +m[2], col: +m[3], sev: m[4] === "fatal error" ? "error" : m[4], msg: m[5], extra: [] };
      diags.push(cur); items.push(cur);
    } else if (cur && line !== "" && (/^\s/.test(line) || /^[ ~^]+$/.test(line) || /^\s*\d+ \|/.test(line))) {
      cur.extra.push(line);
    } else {
      cur = null;
      if (line.trim() !== "") { other.push(line); items.push({ text: line }); }
    }
  }
  return { diags, other, items };
}

export class Compiler {
  constructor() { this.em = null; this.ready = false; }

  // onProgress({phase, loaded, total, text})
  async boot(onProgress, libTextIn) {
    const say = (phase, text, loaded, total) => onProgress && onProgress({ phase, text, loaded, total });
    // 1. fetch the big files once, with a progress bar ; the compiler's own loader then finds them in the browser cache
    let manifest = null;
    try { manifest = await (await fetch("preload.json", { cache: "no-cache" })).json(); } catch (e) { /* optional */ }
    if (manifest && manifest.files && manifest.files.length) {
      const total = manifest.files.reduce((a, f) => a + f.size, 0);
      let loaded = 0;
      say("download", "Downloading the compiler…", 0, total);
      const queue = manifest.files.slice();
      const worker = async () => {
        while (queue.length) {
          const f = queue.shift();
          try {
            const r = await fetch(f.url);
            if (!r.ok) throw new Error(r.status);
            const rd = r.body.getReader();
            for (;;) { const { done, value } = await rd.read(); if (done) break; loaded += value.length; say("download", "Downloading the compiler…", loaded, total); }
          } catch (e) { loaded += f.size; /* the compiler will fetch it itself */ }
        }
      };
      await Promise.all([worker(), worker(), worker(), worker()]);
    }
    // 2. start clang in a worker
    say("start", "Starting clang…");
    this.em = new EmceptionClient(WORKER);
    await this.em.init();
    // 3. install the SDL3 headers + library, and the graphics library
    say("sdl", "Installing SDL3…");
    const pack = new Uint8Array(await (await fetch(SYSROOT_PACK)).arrayBuffer());
    const hl = new DataView(pack.buffer, pack.byteOffset).getUint32(0, true);
    const hdr = JSON.parse(new TextDecoder().decode(pack.subarray(4, 4 + hl)));
    let off = 4 + hl;
    const made = new Set();
    for (const f of hdr.files) {
      const path = "/working/sdl3/" + f.path, dir = path.split("/").slice(0, -1).join("/");
      if (!made.has(dir)) { await this.em.mkdirTree(dir); made.add(dir); }
      await this.em.writeFile(path, pack.slice(off, off + f.size));
      off += f.size;
    }
    this.sdlVersion = (String(hdr.version).match(/SDL \d+\.\d+\.\d+/) || ["SDL3"])[0];
    say("lib", "Installing the FPToolkit library…");
    const lib = libTextIn || await (await fetch(LIB_FILE)).text();
    this.libText = lib;
    await this.em.mkdirTree("/working/fptoolkit");
    await this.em.writeFile("/working/fptoolkit/" + LIB_FILE, lib);
    // programs written for the original X11 library say  #include "FPToolkit.c"  : let those compile unchanged
    await this.em.writeFile("/working/fptoolkit/FPToolkit.c", '#include "' + LIB_FILE + '"\n');
    // every program : sleep()/usleep() give the browser its turn (see fpt_web.h)
    await this.em.writeFile("/working/fptoolkit/fpt_web.h", await (await fetch("fpt_web.h")).text());
    this.ready = true;
    say("done", "Ready");
  }

  // files : {name: text} (the user's project) ; sources : names to compile ; out : output program name
  async build({ files, sources, out = "a.out", settings }) {
    if (!this.ready) throw new Error("The compiler is not ready yet.");
    const em = this.em;
    for (const [name, text] of Object.entries(files)) await em.writeFile("/working/" + name, text);
    const outJs = "/working/__out_" + out.replace(/[^A-Za-z0-9_.-]/g, "_") + ".js";
    try { await em.unlink(outJs); } catch (e) { /* not there yet : fine */ }
    const flags = [
      settings.opt || "-O1", ...(settings.warn || "").split(/\s+/), settings.std || "", ...(settings.extra || "").split(/\s+/),
    ].filter(Boolean);
    const cmd = ["emcc", ...sources, "-o", outJs,
      "-isystem", "/working/fptoolkit", "-isystem", "/working/sdl3/include", "-include", "/working/fptoolkit/fpt_web.h", "-D_DEFAULT_SOURCE",
      "/working/sdl3/lib/libSDL3.a",
      "-sASYNCIFY", "-sALLOW_MEMORY_GROWTH=1", "-sSINGLE_FILE=1", "-sENVIRONMENT=web", "-sEXIT_RUNTIME=1", "-sFORCE_FILESYSTEM=1", "-sEXPORTED_FUNCTIONS=_main,_fflush",
      "-sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8,stringToNewUTF8,writeArrayToMemory,dynCall,FS",
      ...flags].join(" ");
    const t0 = performance.now();
    const r = await em.run(cmd);
    const seconds = (performance.now() - t0) / 1000;
    const text = [r.stdout || "", r.stderr || ""].join("\n");
    const parsed = parseDiagnostics(text);
    const result = { ok: r.returncode === 0, rc: r.returncode, seconds, diags: parsed.diags, other: parsed.other, items: parsed.items, raw: text, js: null, cmd };
    if (result.ok) result.js = await em.readFile(outJs, { encoding: "utf8" });
    return result;
  }
}
