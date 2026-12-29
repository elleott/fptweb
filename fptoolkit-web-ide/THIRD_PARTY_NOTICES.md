# Third-party software in the FPToolkit Web IDE

| Component | Where | License | Source |
|---|---|---|---|
| CodeMirror 5.65.18 (editor) | `vendor/codemirror/` (bundled from the upstream ES-module sources into one file; code unchanged) | MIT, see `licenses/CodeMirror-MIT.txt` | https://github.com/codemirror/codemirror5 |
| Emception (clang/LLVM, lld, Binaryen, CPython, Emscripten 3.1.24 compiled to WebAssembly; demo branch, commit 9f45133) | `emception/` | MIT OR Apache-2.0, see `licenses/emception/` | https://github.com/jprendes/emception |
| LLVM / clang / lld | inside `emception/` | Apache-2.0 with LLVM exceptions | https://llvm.org |
| Emscripten | inside `emception/` (compiler JS and sysroot libraries such as libc) | MIT and University of Illinois/NCSA | https://emscripten.org |
| Binaryen | inside `emception/` | Apache-2.0 | https://github.com/WebAssembly/binaryen |
| CPython | inside `emception/` (Emscripten runs on it) | PSF License | https://www.python.org |
| SDL 3.4.2 | `sdl3-web/sdl3-sysroot.pack` (headers and static library built with Emscripten 3.1.24) | zlib, see `licenses/SDL3-zlib.txt` | https://libsdl.org |
| FPToolkit / FPToolkit_sdl3.c | `FPToolkit_sdl3.c` | the author's own license (GPLv3 header in the original FPToolkit.c files) | |

The notices of the JavaScript packages that Emception's own demo bundles are in `licenses/emception/demo-bundle-notices.txt`.
The full license texts of LLVM, Emscripten, Binaryen and CPython are available from the links above; they are not
re-copied here because I only have the upstream project descriptions, not each text from the compiled binaries.
