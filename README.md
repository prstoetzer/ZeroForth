# ZeroForth

A complete Forth programming environment for the M5Stack **CardputerZero**.
Type a word, press Enter, and it runs: ZeroForth turns the CardputerZero into
a pocket computer you program on the spot, with its own editor, built-in help,
colour graphics, sound and direct access to the hardware.

![The ZeroForth prompt](screenshots/01-prompt.png)
![The editor](screenshots/02-editor.png)
![Mandelbrot set](screenshots/03-mandelbrot.png)
![A clock running as a background task](screenshots/04-clock.png)
![Rig control panel](screenshots/05-rig.png)
![Keyboard help](screenshots/06-help.png)

## Features

- **Forth-2012**, compiled to fast threaded code, with 64-bit cells. Passes the
  Forth 2012 test suite in every word set: core, core extensions, double
  numbers, exceptions, facility, files, floating point (with the IEEE and
  Paranoia tests), locals, memory allocation, programming tools, search
  order, strings and blocks.
- **Interactive prompt** with history, Tab completion, a 2000-line scrollback
  and error messages that underline the word at fault. Ctrl+C stops a runaway
  program; bad memory accesses and stack overflows are caught, not fatal.
- **Full-screen editor** with syntax colouring, undo and redo, selection, find
  and replace, and automatic backups. Ctrl+R saves and runs the file, and an
  error brings you straight back to the line. `LOCATE word` opens a word's
  source. There is a block editor for 1024-byte screens too.
- **Help for every word**: `HELP word`, `APROPOS topic`, `SEE word`, and a
  quick-reference card with the keyboard map on fn+H.
- **Graphics** on the 320x170 screen: pixels, lines, rectangles, circles,
  ellipses, polygons, flood fill, text in four fonts at any scale, PNG/JPEG
  images, turtle graphics and flicker-free animation. Text, split and
  full-screen graphics views.
- **Sound**: four voices with five waveforms, a music macro language,
  Morse code with Farnsworth timing, and WAV/MP3/FLAC playback.
- **Hardware**: GPIO, I2C, SPI, serial ports, infrared send and receive,
  battery, backlight, CPU temperature, the motion sensor and the Grove port.
- **Networking**: TCP clients and servers and UDP, through the file words.
- **Multitasking**: cooperative tasks that keep running while you type.
- **19 examples** including Snake, Dodge, Life, a Mandelbrot explorer, plasma
  and starfield demos, turtle fractals, a Koch-method Morse trainer,
  Maidenhead grid tools and a rig-control panel for Hamlib `rigctld` or Icom
  CI-V.

## Installing

Copy `zeroforth_1.0.1-1_arm64.deb` to the CardputerZero and install it:

    sudo apt install ./zeroforth_1.0.1-1_arm64.deb

ZeroForth then appears in the launcher. It also runs in any terminal, over
SSH for example: just type `zeroforth`.

## A first session

    2 3 + .                     \ prints 5
    : SQUARE ( n -- n*n ) DUP * ;
    7 SQUARE .                  \ prints 49
    CLS RED COLOR 160 85 40 FILL-CIRCLE
    S" CQ CQ DE N0CALL" MORSE
    EDIT hello                  \ write a program; Ctrl+R runs it
    INCLUDE examples/snake.fs   \ play

The CardputerZero keyboard has no symbol keys: symbols are on the **sym**
layer (tap sym, then a key: sym+S is `:`, sym+A is `;`, sym+B is `.`), and
the arrows and function keys are on the **fn** layer (fn+F/X/Z/C are the
arrows, fn+H opens the help). Hold Esc, or type `BYE`, to leave.

The [manual](docs/MANUAL.md) has a short tutorial and the details of every
part of the system; [docs/glossary.txt](docs/glossary.txt) describes every word.

## Learning Forth with ZeroForth

[**Forth in Your Pocket**](docs/book/forth-in-your-pocket.md) is a full
tutorial book for ZeroForth. It starts from nothing and goes all the way to
how Forth works inside: 22 chapters on the stack, defining words, decisions
and loops, memory, text, files and the editor, floating point, graphics and
turtle fractals, sound and Morse, a complete game, multitasking, hardware,
networking, and projects for radio amateurs. Every chapter ends with
exercises, and the answers are in the back.

## Building

ZeroForth needs CMake and a C11 compiler; the desktop build also uses SDL2.

    cmake -S . -B build
    cmake --build build -j
    build/zeroforth                 # in this terminal
    build/zeroforth --sdl           # in a window that looks like the device
    ctest --test-dir build          # Forth 2012, floating-point and own tests

Cross-compile for the CardputerZero (Debian trixie arm64) and make the
package:

    cmake -S . -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
    cmake --build build-arm64 -j --target deb

The package is written to `build-arm64/dist/`.

## Licence

MIT, copyright 2026 Paul Stoetzer, N8HM. The Spleen fonts (BSD 2-clause),
miniaudio and stb (public domain or MIT) are compiled in; the Forth 2012 test
suite in `tests/forth2012` keeps its own notices. See `packaging/copyright`.
