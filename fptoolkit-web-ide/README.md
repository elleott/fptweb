# FPToolkit Web IDE

Write C with graphics in your browser and run it right there. No installation, no server that compiles for you:
the compiler (clang) runs inside the web page, and your program draws with **FPToolkit_sdl3.c** on top of **SDL3**.

```
 ┌─ editor (C syntax colors) ───┐ ┌─ graphics window ─────────┐
 │ #include "FPToolkit_sdl3.c"  │ │  your program draws here  │
 │ int main() { ... }           │ ├─ terminal ────────────────┤
 │                              │ │ $ gcc shapes.c -o shapes  │
 └──────────────────────────────┘ └───────────────────────────┘
```

## 1. Run it on your own computer (2 minutes)

You need Python 3 (already on Ubuntu / WSL; on Windows/macOS install it from python.org).

```bash
cd fptoolkit-web-ide
python3 serve.py
```

Your browser opens `http://localhost:8000`. The first start downloads the compiler from your own disk into the
page (about 45 MB, a few seconds); later starts are quicker.

Do **not** double-click `index.html`: browsers refuse to start the compiler from a `file://` page. Use `serve.py`.

## 2. Put it online ("fully online")

The IDE is plain static files, so any static web host works. No special server settings are needed
(I tested without the cross-origin-isolation headers that some WebAssembly projects require).

**GitHub Pages** (free):
1. Create a new public repository on github.com, e.g. `fptoolkit-ide`.
2. Upload the *contents* of this folder (`index.html`, `css/`, `js/`, `vendor/`, `emception/`, `sdl3-web/`, `FPToolkit_sdl3.c`,
   `fpt_web.h`, `preload.json`, `licenses/`, the `.nojekyll` file). Largest file is 23.5 MB, under GitHub's 100 MB limit.
   With git: `git add -A && git commit -m "IDE" && git push`. (The web upload page can take folders by drag and drop.)
3. Settings → Pages → "Deploy from a branch" → `main` / root. After a minute the IDE is at
   `https://YOUR-NAME.github.io/fptoolkit-ide/`.

Netlify ("drag your folder onto the page"), Cloudflare Pages, a university web directory or nginx/Apache work the same way.
Give the page address to students: nothing to install on their side.

Files are saved **in each visitor's own browser** (localStorage). Nothing is uploaded to any server.

## 3. Using it

* **Run** (or Ctrl+Enter): compiles the file in the active tab and starts it. Errors show in the terminal; click a
  `file:line:col` link to jump to the problem. Red/yellow marks appear in the editor margin.
* **Examples** menu: shapes, click-to-draw, an animation, sine plot, Mandelbrot, text input, and your `FPToolkitDemoB.c`.
* Programs use `#include "FPToolkit_sdl3.c"` exactly as on your own computer, so code moves both ways without edits.
  Older programs that say `#include "FPToolkit.c"` compile unchanged too. The library is the locked tab at the right of the file tabs.
* **Open… / drag and drop** to bring `.c` and `.h` files in; **Download** (Ctrl+S) to take the current file out.
  Double-click a tab to rename it.
* **Terminal** (`help` lists everything): `ls`, `cat`, `edit`, `rm`, `mv`, `cp`, `gcc FILE.c -o NAME`, `./NAME`, `download FILE`...
  `-lm` and `-lX11` flags are accepted and ignored (SDL3 and the math library are always linked).
  Ctrl+C stops a program.
* **Input for `scanf` / `fgets`**: type it into "Program input" above the terminal before running, or just run: the browser asks
  at the moment your program waits for input.
* `G_save_to_bmp_file("x.bmp")` makes the browser **download** the file (it is byte-identical to what the native program writes).
* A window bigger than its pane is shrunk to fit ("Fit to pane" toggles real size). Mouse positions stay exact.
  (On your own computer the library still shortens a window that is bigger than your screen, as the original did; in the browser it keeps the size you asked for and scales the picture instead.)
* `usleep()` / `sleep()` are redirected so that animation loops stay smooth and the Stop button keeps working.
* Settings (⚙): theme, editor font size, terminal font size, optimization, warnings, C standard, extra compiler flags.

## 4. Things you should know (honest list)

* **It is not a remote Linux server.** The terminal is a small imitation of a shell; everything (compiler and program) runs
  on the visitor's computer inside the browser tab. That is what makes it "fully online" with no server to run, but you cannot
  `apt install` anything or run other programs.
* **A program stuck in a loop that never draws, waits, or calls `usleep` freezes the browser tab** (a web page has one thread).
  The code is auto-saved, so close/reload the tab and fix the loop. Loops that call `G_display_image()`, any `G_wait_...`, or
  `usleep()` are fine and can be stopped.
* **Speed**: the first start downloads about 45 MB (cached afterwards). A build takes about 5 s (the first one after opening the
  page about 12 s, because everything is still warming up). The "Faster programs (-O2)" setting can take 40+ seconds per build.
  Compiled programs themselves run at near-native WebAssembly speed.
* **Programs cannot read the files in your project** (an `fopen("notes.txt")` will not find the editor's files; the program has its own
  empty in-memory disk). Pictures for `G_display_bmp_file` therefore are not available. Files the program *writes* are only
  offered for download for images saved with the FPToolkit save functions.
* **Compiler vintage**: the in-browser compiler is Emception's last public build (built Feb 2023, with Emscripten 3.1.24 from late 2022). That
  project is no longer updated. It compiles all of FPToolkit and SDL3 fine, but you will not get the newest C compiler warnings.
* **Browsers**: developed and tested in Chromium (headless Chrome) only. Firefox, Safari and phone browsers were *not* tested
  by me (a phone-sized screen was only tried in an emulated Chromium window); they should work (everything used is standard WebAssembly), but report anything odd. The narrow-screen layout shows one panel at a time (Editor / Graphics / Terminal tabs at the bottom).
* One crash type could not be tested: in the headless Chromium I had available, an *out-of-bounds memory write* kills the whole
  page instead of raising a catchable error (that is a quirk of that test browser, real Chrome reports "memory access out of
  bounds", and the IDE has a message ready for it). Aborts, divide-by-zero, exit codes, and link errors were tested.
* Saved files live in the browser's localStorage. "Clear site data" or a private window deletes them: Download what matters.

## 5. What is inside

| Path | What |
|---|---|
| `index.html`, `css/`, `js/` | the IDE (plain JavaScript modules, no build step) |
| `vendor/codemirror/` | CodeMirror 5.65.18 (MIT), the code editor |
| `emception/` | the in-browser compiler (Emception, Feb 2023 build; only the files the IDE needs, 39 MB) |
| `sdl3-web/sdl3-sysroot.pack` | SDL 3.4.2 headers + `libSDL3.a`, built for the browser with the same Emscripten 3.1.24 (software renderer) |
| `FPToolkit_sdl3.c` | your SDL3 port of FPToolkit, including the browser hooks (`#ifdef __EMSCRIPTEN__`) |
| `fpt_web.h` | tiny header force-included into every program: makes `sleep`/`usleep` yield to the browser |
| `preload.json` | list of big files fetched first, so the loading bar can show real progress |
| `serve.py` | local web server (optional, see section 1) |
| `licenses/` | licenses of the parts above, see also `THIRD_PARTY_NOTICES.md` |

How a build works: your files are written into the compiler's in-memory disk, then
`emcc main.c -o a.js -isystem /working/fptoolkit -isystem /working/sdl3/include -include fpt_web.h -D_DEFAULT_SOURCE libSDL3.a -sASYNCIFY -sSINGLE_FILE=1 ...`
runs (you can see it in `js/compiler.js`). The resulting JavaScript/WebAssembly is loaded into a sandboxed `<iframe>`
(no access to the IDE page or your saved files) whose `<canvas>` is the SDL window; `printf`/`scanf` are connected to the terminal.

## 6. Troubleshooting

* **Blank page / "The IDE can not start here"**: you opened it from a folder; use `python3 serve.py` (section 1).
* **"The compiler could not start"**: use a recent Chrome, Edge, Firefox or Safari; check you are online on first load (when
  hosted) and that nothing blocks `.wasm` files. The page shows a "Try again" button.
* **A build fails with a strange message about `emception/....a` (HTTP 404)**: the trimmed `emception/` folder holds exactly the files
  needed for the IDE's normal flags. If you add unusual compiler flags that need more of the toolchain, replace the folder by the
  complete original (about 600 MB, pinned to the version this IDE was tested with):
  ```bash
  git clone https://github.com/jprendes/emception.git --branch demo --single-branch emception-full
  cd emception-full && git checkout 9f45133 && cd ..
  cp -r emception-full/* emception/        # then delete emception-full
  ```
* **Program output is missing a line**: output without a trailing newline appears when the program next reads input or ends.
* **Reset everything**: Settings → "Delete all my saved files…".
* **Updating `FPToolkit_sdl3.c`**: replace the file next to `index.html` (and hard-reload the page, Ctrl+Shift+R).

## 7. Credits and licenses

CodeMirror (MIT), Emception by Jorge Prendes (MIT OR Apache-2.0) which packages LLVM/clang, lld, Binaryen, CPython and
Emscripten, SDL3 (zlib), and FPToolkit by Ely. Details in `THIRD_PARTY_NOTICES.md`.
