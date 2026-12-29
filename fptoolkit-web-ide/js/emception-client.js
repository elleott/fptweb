// Minimal client for the Emception worker (which speaks the Comlink wire protocol).
// Only what the IDE needs : init, run, and a few file system calls.  No library required.
export class EmceptionClient {
  constructor(workerUrl) {
    this.worker = new Worker(workerUrl);
    this.nextId = 1;
    this.pending = new Map();
    this.worker.addEventListener("message", (e) => {
      const m = e.data;
      if (!m || m.id === undefined) return;
      const p = this.pending.get(m.id);
      if (!p) return;
      this.pending.delete(m.id);
      const v = m;   // the reply itself is the wire value ({type, value, id})
      if (v && v.type === "HANDLER" && v.name === "throw") {
        const err = v.value && v.value.isError ? Object.assign(new Error(v.value.value.message), v.value.value) : v.value && v.value.value;
        p.reject(err instanceof Error ? err : new Error(String(err)));
      } else {
        p.resolve(v.value);
      }
    });
    this.worker.addEventListener("error", (e) => {
      for (const p of this.pending.values()) p.reject(new Error("worker error: " + (e.message || "unknown")));
      this.pending.clear();
    });
  }
  _call(path, args = []) {
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { resolve, reject });
      this.worker.postMessage({
        id, type: "APPLY", path,
        argumentList: args.map((value) => ({ type: "RAW", value })),
      });
    });
  }
  init()                      { return this._call(["init"]); }
  run(cmd)                    { return this._call(["run"], [cmd]); }
  writeFile(path, data)       { return this._call(["fileSystem", "writeFile"], [path, data]); }
  readFile(path, opts)        { return this._call(["fileSystem", "readFile"], opts ? [path, opts] : [path]); }
  mkdirTree(path)             { return this._call(["fileSystem", "mkdirTree"], [path]); }
  unlink(path)                { return this._call(["fileSystem", "unlink"], [path]); }
  // note : do not call fileSystem.analyzePath here, its result holds functions and can not be sent between threads
}
