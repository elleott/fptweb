// Runs a compiled program in a sandboxed <iframe> : it gets its own canvas (the SDL window), and its
// printf/scanf are connected to the terminal with postMessage.  "sandbox" without allow-same-origin
// means the program can not touch the IDE page or the saved files, whatever the C code does.
function pageFor(js, stdin, fit) {
  const safeJs = js.replace(/<\/script/gi, "<\\/script");
  return `<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>program</title>
<style>html,body{margin:0;height:100%;background:#0b0e14}body{overflow:auto}canvas{display:block;outline:none}</style></head>
<body><canvas id="canvas" tabindex="0" oncontextmenu="event.preventDefault()"></canvas>
<script>
(function () {
  var P = function (o) { try { parent.postMessage(o, "*"); } catch (e) {} };
  var queue = ${JSON.stringify(stdin)};            // lines typed ahead of time : [{s, echo}]
  var realPrompt = window.prompt.bind(window);
  var dec = new TextDecoder();
  var tail = "";                                    // the unfinished last line of output (shown in the input dialog)
  function seen(s) { var i = s.lastIndexOf("\\n"); tail = i < 0 ? tail + s : s.slice(i + 1); }
  function flushPartial() {                         // text printed without a newline (printf("Enter n: "))
    try {
      var t = Module.FS && Module.FS.streams[1] && Module.FS.streams[1].tty;
      if (t && t.output && t.output.length) { var s = dec.decode(new Uint8Array(t.output)); seen(s); P({ t: "out", s: s }); t.output.length = 0; }
    } catch (e) {}
  }
  // stdin : each read() by the program (scanf, fgets, getchar...) gets ONE line.  The line comes from
  // what was typed ahead of time (terminal / "Program input" box) or, if there is none, from the
  // browser's own input dialog.  So a dialog only appears at the moment the program really needs text.
  var cur = null, curPos = 0, eof = false;
  function nextLine() {
    try { Module._fflush(0); } catch (e) {}           // musl keeps  printf("Enter n: ")  in its buffer ; push it out,
    flushPartial();                                   // then show it before asking
    var item = queue.shift();
    if (!item) {
      P({ t: "waiting" });
      var v = realPrompt((tail ? tail : "Your program is waiting for input.") + "\\n\\n(Cancel = end of input)");
      if (v === null) { eof = true; P({ t: "out", s: "\\n" }); return false; }
      item = { s: v, echo: true };
    }
    tail = "";
    if (item.echo) P({ t: "out", s: item.s + "\\n" });
    cur = new TextEncoder().encode(item.s + "\\n"); curPos = 0;
    return true;
  }
  function stdinRead(stream, buffer, offset, length) {
    if (eof) return 0;
    if (!cur || curPos >= cur.length) { if (!nextLine()) return 0; }
    var n = Math.min(length, cur.length - curPos);
    buffer.set(cur.subarray(curPos, curPos + n), offset);
    curPos += n;
    return n;
  }
  function installStdin() {
    try {
      var FS = Module.FS, st = FS.streams[0];
      st.stream_ops = Object.assign({}, st.stream_ops, { read: stdinRead });
    } catch (e) { P({ t: "jserror", s: "stdin hook failed: " + e }); }
  }
  window.addEventListener("message", function (e) {
    var d = e.data || {};
    if (d.t === "stdin") queue.push({ s: d.s, echo: false });
    else if (d.t === "fit") { fit = !!d.v; place(); }
    else if (d.t === "shot") { try { P({ t: "shot", url: document.getElementById("canvas").toDataURL("image/png") }); } catch (x) { P({ t: "shot", url: null }); } }
  });
  window.addEventListener("focus", function () { P({ t: "focus", v: 1 }); });
  window.addEventListener("blur", function () { P({ t: "focus", v: 0 }); });
  function describe(x) { return x && x.name && x.message !== undefined ? x.name + ": " + x.message : String(x); }
  window.addEventListener("error", function (e) { P({ t: "jserror", s: e.error ? describe(e.error) : String(e.message || e) }); });
  window.addEventListener("unhandledrejection", function (e) { P({ t: "jserror", s: describe(e.reason) }); });
  setInterval(flushPartial, 120);
  var cv = document.getElementById("canvas"), lw = 0, lh = 0, fit = ${fit ? "true" : "false"};
  // "fit" : a window bigger than the pane is shrunk (never enlarged).  The canvas keeps its real size ;
  // only the display is scaled, and SDL turns mouse positions back into window pixels by itself.
  function place() {
    var cw = cv.offsetWidth, ch = cv.offsetHeight, W = innerWidth, H = innerHeight;
    if (!cw || !ch) return;
    if (fit) {
      var s = Math.min(1, W / cw, H / ch);
      document.body.style.overflow = "hidden";
      cv.style.position = "absolute"; cv.style.transformOrigin = "0 0"; cv.style.transform = s < 1 ? "scale(" + s + ")" : "none";
      cv.style.left = Math.max(0, (W - cw * s) / 2) + "px"; cv.style.top = Math.max(0, (H - ch * s) / 2) + "px";
    } else {
      document.body.style.overflow = "auto";
      cv.style.position = ""; cv.style.transform = ""; cv.style.left = ""; cv.style.top = "";
    }
  }
  var opened = false;                                // has the program opened a graphics window yet ?
  setInterval(function () {
    if (!opened && (cv.style.width || cv.width !== 300 || cv.height !== 150)) { opened = true; P({ t: "window" }); }
    if (opened && (cv.width !== lw || cv.height !== lh)) { lw = cv.width; lh = cv.height; P({ t: "size", w: lw, h: lh }); }
    place();
  }, 120);
  window.addEventListener("resize", place);
  window.Module = {
    canvas: cv,
    print: function (s) { tail = ""; P({ t: "out", s: s + "\\n" }); },
    printErr: function (s) { P({ t: "err", s: s + "\\n" }); },
    onRuntimeInitialized: installStdin,
    onExit: function (c) { flushPartial(); P({ t: "exit", code: c }); },
    onAbort: function (w) { P({ t: "abort", s: String(w) }); }
  };
  P({ t: "started" });
})();
<\/script>
<script>${safeJs}<\/script>
</body></html>`;
}

export class Runner {
  constructor(host, handlers) {
    this.host = host; this.h = handlers; this.frame = null; this.url = null; this.running = false;
    window.addEventListener("message", (e) => this._msg(e));
  }
  start(js, stdinLines, fit) {
    this.stop(true);
    const frame = document.createElement("iframe");
    frame.title = "Your program's graphics window";
    frame.setAttribute("sandbox", "allow-scripts allow-modals allow-downloads");
    this.url = URL.createObjectURL(new Blob([pageFor(js, stdinLines.map((s) => ({ s, echo: true })), fit)], { type: "text/html" }));
    frame.src = this.url;
    frame.style.visibility = "hidden";               // shown when the program opens its window (text-only programs have none)
    this.host.appendChild(frame);
    this.frame = frame; this.running = true;
    frame.addEventListener("load", () => { try { frame.focus(); } catch (e) {} }, { once: true });
  }
  stop(silent) {
    const was = this.running;
    this.running = false;
    if (this.frame) { this.frame.src = "about:blank"; this.frame.remove(); this.frame = null; }
    if (this.url) { URL.revokeObjectURL(this.url); this.url = null; }
    if (was && !silent && this.h.onStopped) this.h.onStopped();
  }
  hasFrame() { return !!this.frame; }
  sendStdin(s) { if (this.frame) this.frame.contentWindow.postMessage({ t: "stdin", s }, "*"); }
  setFit(v) { if (this.frame) this.frame.contentWindow.postMessage({ t: "fit", v }, "*"); }
  screenshot() { if (this.frame) this.frame.contentWindow.postMessage({ t: "shot" }, "*"); }
  focus() { if (this.frame) { try { this.frame.focus(); } catch (e) {} } }
  _msg(e) {
    if (!this.frame || e.source !== this.frame.contentWindow) return;
    const d = e.data || {};
    switch (d.t) {
      case "out": this.h.onOut(d.s, false, !!d.user); break;
      case "err": this.h.onOut(d.s, true); break;
      case "exit": this.running = false; this.h.onExit(d.code); break;
      case "abort": case "jserror": if (this.running) this.h.onError && this.h.onError(d.s, d.t); break;
      case "window": this.frame.style.visibility = "inherit"; this.h.onWindow && this.h.onWindow(); break;
      case "size": this.h.onSize && this.h.onSize(d.w, d.h); break;
      case "focus": this.h.onFocus && this.h.onFocus(!!d.v); break;
      case "waiting": this.h.onWaiting && this.h.onWaiting(); break;
      case "shot": this.h.onShot && this.h.onShot(d.url); break;
    }
  }
}
