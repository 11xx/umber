// The WASI (preview 1) a module built with umber's web build needs to run in a page: files read from
// memory, standard output and error passed on a line at a time, the clocks and random bytes. The
// module sees one directory, `/`, holding the files given by their absolute paths; it can open and
// read them, and nothing it does writes a file. Every call it makes that this does not offer
// answers ENOSYS.

const SUCCESS = 0, BADF = 8, INVAL = 28, NOENT = 44, NOSYS = 52, ISDIR = 31;
const PREOPEN = 3;

export class Wasi {
  /** FILES maps an absolute path to its bytes; OUT and ERR take each line written to fds 1 and 2. */
  constructor({ files = new Map(), args = [], out = (line) => console.log(line), err = (line) => console.error(line) } = {}) {
    this.files = files;
    this.args = args;
    this.sinks = { 1: { write: out, held: "" }, 2: { write: err, held: "" } };
    this.open = new Map();
    this.next = PREOPEN + 1;
    this.memory = null;
    this.decoder = new TextDecoder();
  }

  /** Has the calls read and write INSTANCE's memory, and runs its reactor's initialisation. */
  start(instance) {
    this.memory = instance.exports.memory;
    instance.exports._initialize?.();
  }

  view() { return new DataView(this.memory.buffer); }
  bytes() { return new Uint8Array(this.memory.buffer); }
  string(at, length) { return this.decoder.decode(this.bytes().subarray(at, at + length)); }

  imports() {
    const w = this;
    const list = (strings, at, buffer) => {
      const v = w.view(), b = w.bytes(), encoder = new TextEncoder();
      for (const s of strings) {
        v.setUint32(at, buffer, true);
        at += 4;
        const e = encoder.encode(s + "\0");
        b.set(e, buffer);
        buffer += e.length;
      }
      return SUCCESS;
    };
    const sizes = (strings, count, size) => {
      const v = w.view();
      v.setUint32(count, strings.length, true);
      v.setUint32(size, strings.reduce((n, s) => n + new TextEncoder().encode(s).length + 1, 0), true);
      return SUCCESS;
    };
    return {
      args_get: (argv, buffer) => list(w.args, argv, buffer),
      args_sizes_get: (count, size) => sizes(w.args, count, size),
      environ_get: () => SUCCESS,
      environ_sizes_get: (count, size) => sizes([], count, size),
      clock_res_get: (id, out) => { w.view().setBigUint64(out, 1000n, true); return SUCCESS; },
      clock_time_get: (id, precision, out) => {
        const ns = id === 0 ? BigInt(Date.now()) * 1000000n : BigInt(Math.round((performance.timeOrigin + performance.now()) * 1e6));
        w.view().setBigUint64(out, ns, true);
        return SUCCESS;
      },
      random_get: (at, length) => { crypto.getRandomValues(w.bytes().subarray(at, at + length)); return SUCCESS; },
      proc_exit: (code) => { throw new Error(`the module exited with ${code}`); },
      sched_yield: () => SUCCESS,
      fd_prestat_get: (fd, out) => {
        if (fd !== PREOPEN) return BADF;
        const v = w.view();
        v.setUint8(out, 0);
        v.setUint32(out + 4, 1, true);
        return SUCCESS;
      },
      fd_prestat_dir_name: (fd, at, length) => {
        if (fd !== PREOPEN) return BADF;
        w.bytes()[at] = 0x2f;
        return SUCCESS;
      },
      path_open: (dirfd, flags, at, length, oflags, rights, inheriting, fdflags, out) => {
        if (dirfd !== PREOPEN) return BADF;
        if (oflags & (1 | 4 | 8)) return NOSYS; // create, exclusive or truncate: nothing here writes
        const path = "/" + w.string(at, length).replace(/^\/+/, "");
        if (oflags & 2) return [...w.files.keys()].some((f) => f.startsWith(path + "/")) ? ISDIR : NOENT;
        const data = w.files.get(path);
        if (data === undefined) return NOENT;
        const fd = w.next++;
        w.open.set(fd, { data, at: 0 });
        w.view().setUint32(out, fd, true);
        return SUCCESS;
      },
      fd_close: (fd) => (w.open.delete(fd) ? SUCCESS : BADF),
      fd_fdstat_get: (fd, out) => {
        const v = w.view();
        for (let k = 0; k < 24; k++) v.setUint8(out + k, 0);
        v.setUint8(out, fd === PREOPEN ? 3 : fd <= 2 ? 2 : 4);
        v.setBigUint64(out + 8, 0xffffffffn, true);
        v.setBigUint64(out + 16, 0xffffffffn, true);
        return fd <= PREOPEN || w.open.has(fd) ? SUCCESS : BADF;
      },
      fd_fdstat_set_flags: () => SUCCESS,
      fd_filestat_get: (fd, out) => {
        const f = w.open.get(fd);
        if (f === undefined) return BADF;
        const v = w.view();
        for (let k = 0; k < 64; k++) v.setUint8(out + k, 0);
        v.setUint8(out + 16, 4);
        v.setBigUint64(out + 32, BigInt(f.data.length), true);
        return SUCCESS;
      },
      fd_seek: (fd, offset, whence, out) => {
        const f = w.open.get(fd);
        if (f === undefined) return BADF;
        const base = whence === 0 ? 0 : whence === 1 ? f.at : f.data.length;
        const to = base + Number(offset);
        if (to < 0) return INVAL;
        f.at = to;
        w.view().setBigUint64(out, BigInt(to), true);
        return SUCCESS;
      },
      fd_tell: (fd, out) => {
        const f = w.open.get(fd);
        if (f === undefined) return BADF;
        w.view().setBigUint64(out, BigInt(f.at), true);
        return SUCCESS;
      },
      fd_read: (fd, iovs, count, out) => {
        const f = w.open.get(fd);
        if (f === undefined) return BADF;
        const v = w.view(), b = w.bytes();
        let read = 0;
        for (let k = 0; k < count; k++) {
          const at = v.getUint32(iovs + 8 * k, true), length = v.getUint32(iovs + 8 * k + 4, true);
          const chunk = f.data.subarray(f.at, f.at + length);
          b.set(chunk, at);
          f.at += chunk.length, read += chunk.length;
          if (chunk.length < length) break;
        }
        v.setUint32(out, read, true);
        return SUCCESS;
      },
      fd_pread: (fd, iovs, count, offset, out) => {
        const f = w.open.get(fd);
        if (f === undefined) return BADF;
        const v = w.view(), b = w.bytes();
        let read = 0, from = Number(offset);
        for (let k = 0; k < count; k++) {
          const at = v.getUint32(iovs + 8 * k, true), length = v.getUint32(iovs + 8 * k + 4, true);
          const chunk = f.data.subarray(from, from + length);
          b.set(chunk, at);
          from += chunk.length, read += chunk.length;
        }
        v.setUint32(out, read, true);
        return SUCCESS;
      },
      fd_write: (fd, iovs, count, out) => {
        const sink = w.sinks[fd];
        if (sink === undefined) return BADF;
        const v = w.view();
        let written = 0;
        for (let k = 0; k < count; k++) {
          const at = v.getUint32(iovs + 8 * k, true), length = v.getUint32(iovs + 8 * k + 4, true);
          sink.held += w.string(at, length);
          written += length;
        }
        const lines = sink.held.split("\n");
        sink.held = lines.pop();
        for (const line of lines) sink.write(line);
        v.setUint32(out, written, true);
        return SUCCESS;
      },
      path_filestat_get: (dirfd, flags, at, length, out) => {
        const path = "/" + w.string(at, length).replace(/^\/+/, "");
        const data = w.files.get(path);
        if (data === undefined) return NOENT;
        const v = w.view();
        for (let k = 0; k < 64; k++) v.setUint8(out + k, 0);
        v.setUint8(out + 16, 4);
        v.setBigUint64(out + 32, BigInt(data.length), true);
        return SUCCESS;
      },
    };
  }

  /** The import object's `wasi_snapshot_preview1`, with every call MODULE imports that is not
   *  offered here answering ENOSYS. */
  importsFor(module) {
    const offered = this.imports();
    for (const { module: from, name, kind } of WebAssembly.Module.imports(module)) {
      if (from === "wasi_snapshot_preview1" && kind === "function" && !(name in offered)) offered[name] = () => NOSYS;
    }
    return offered;
  }
}
