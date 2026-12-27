# tig-web

A web port of The Impossible Game, based on version 1.5.9 for iOS.

## Build

You'll need clang, wasm-ld, wasi-libc, wasi-compiler-rt and Python.

```
./build.py
```

If it can't find wasi-libc, point `WASI_SYSROOT` at it.

## Run

```
python3 -m http.server 8765 --bind 127.0.0.1 -d web
```

Then go to http://127.0.0.1:8765. Tap or press Space to jump. X starts practice mode and drops a flag, C removes the last one, and P pauses.

## Levels

Edit the files in `levels/`, one obstacle per line.

```
spike <x> [height]
block <x> [height]
pit <start x> <end x>
```

Keep them in x order, starting at 666.
