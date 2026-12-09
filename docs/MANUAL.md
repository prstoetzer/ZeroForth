# ZeroForth manual

ZeroForth 1.0 — a Forth-2012 system for the M5Stack CardputerZero.

1. [Starting](#1-starting)
2. [A short tutorial](#2-a-short-tutorial)
3. [The keyboard](#3-the-keyboard)
4. [The screen](#4-the-screen)
5. [Files and the editor](#5-files-and-the-editor)
6. [Blocks](#6-blocks)
7. [Graphics](#7-graphics)
8. [Sound](#8-sound)
9. [Hardware](#9-hardware)
10. [Networking](#10-networking)
11. [Multitasking](#11-multitasking)
12. [Errors and debugging](#12-errors-and-debugging)
13. [Examples and libraries](#13-examples-and-libraries)
14. [The system in detail](#14-the-system-in-detail)
15. [Building from source](#15-building-from-source)

Every word has an entry in the glossary (`docs/glossary.txt`); type
`HELP word` at the prompt to see it, or `APROPOS text` to search it.

---

## 1. Starting

Choose **ZeroForth** in the launcher. The screen shows the banner and the
prompt:

    ZeroForth 1.0.1  Forth-2012 for CardputerZero
    32701 KB free.  HELP for help, fn+H keys.

To leave, type `BYE` or hold **Esc** for a little over a second.

ZeroForth also runs in a terminal (for example over SSH), with colour and
the same line editor:

    zeroforth                      interactive, in this terminal
    zeroforth game.fs              load game.fs, then the prompt
    zeroforth -e "2 3 + . BYE"     run some code and leave
    zeroforth --lcd                use the CardputerZero screen and keyboard

| Option | Meaning |
|---|---|
| `-e`, `--eval CODE` | Interpret CODE. Files and code run in the order given. |
| `--tty` | Use the terminal as the console (the default when there is one). |
| `--lcd` | Use the built-in screen and keyboard (the launcher does this). |
| `--sdl` | A desktop window showing the screen at three times its size (desktop builds). |
| `--headless` | An off-screen screen, driven by `--script FILE`, for tests; `--shots DIR` sets where its screenshots go. |
| `--zoom N` | Window scale for `--sdl`. |
| `--fb DEV`, `--kbd DEV` | The framebuffer and keyboard devices (normally found automatically). |
| `--dict MB` | Dictionary size in megabytes (default 32). |
| `--no-startup` | Do not load `~/forth/startup.fs`. |
| `-v`, `-h` | Version, help. |

When the input is a file or a pipe, ZeroForth reads commands from it without
prompts, and leaves at the end. `KEY` then reads characters from the input,
and gives Esc once the input has ended, so "press a key" loops stop.

### Your files

Everything you make lives in `~/forth`:

| Path | What it is |
|---|---|
| `~/forth/` | The current directory when ZeroForth starts on the device. |
| `~/forth/startup.fs` | Loaded at every start. Made from a template on the first run. |
| `~/forth/examples/` | Your own copies of the examples, made on the first run. |
| `~/forth/blocks.fb` | The block file. |
| `~/forth/screenshots/` | Screenshots (fn+J or `SCREENSHOT`). |
| `~/forth/.history` | The command history (the last 500 lines). |

The installed files are in `/usr/share/zeroforth` (library and examples) and
`/usr/share/doc/zeroforth` (this manual, the glossary and the README).

---

## 2. A short tutorial

### The stack

Forth works with a stack of numbers. A number you type goes on the stack;
a word takes its inputs from the stack and leaves its results there.

    2 3 + .        \ prints 5: 2 and 3 go on the stack, + adds them, . prints
    2 3 4 * + .    \ 14
    .S             \ shows the stack without changing it

`DUP` copies the top item, `DROP` throws it away, `SWAP` exchanges the top
two, `OVER` copies the second, `ROT` brings the third to the top. Arithmetic
is `+ - * / MOD`, comparison is `= < > <> 0=`, logic is `AND OR XOR INVERT`.
Comments are `\` to the end of the line, or `( ... )`.

### New words

A colon definition gives a name to a sequence of words:

    : SQUARE ( n -- n*n )  DUP * ;
    5 SQUARE .         \ 25
    : CUBE ( n -- n^3 )  DUP SQUARE * ;

The comment `( n -- n*n )` is the stack effect: what the word takes and what
it leaves. Writing it is a good habit.

### Decisions and loops

    : TELL ( n -- )  DUP 0< IF ." negative" ELSE ." not negative" THEN DROP ;
    : STARS ( n -- )  0 ?DO [CHAR] * EMIT LOOP ;
    : COUNTDOWN ( n -- )  BEGIN DUP . 1- DUP 0= UNTIL DROP ;
    10 STARS  5 COUNTDOWN

`DO ... LOOP` counts from the second number up to (not including) the first;
`I` is the count. These structures work straight at the prompt too, and run
as soon as they are complete: `10 0 DO I . LOOP` or `5 0> IF ." yes" THEN`. `BEGIN ... UNTIL`, `BEGIN ... AGAIN` and
`BEGIN ... WHILE ... REPEAT` loop on conditions, and `CASE ... OF ... ENDOF
... ENDCASE` chooses between values.

### Variables, values and constants

    VARIABLE SCORE   10 SCORE !   SCORE @ .   5 SCORE +!
    3 VALUE LIVES    LIVES .      2 TO LIVES
    60 CONSTANT MINUTE

Inside a definition, local variables are often clearer:

    : HYPOT ( a b -- c )  {: a b :}  a a * b b * + ;

### Text

    ." Hello"                      \ inside a definition: print text
    S" CardputerZero" TYPE         \ a string is an address and a length
    CHAR A EMIT  65 EMIT           \ characters

### Floating point

Numbers with a decimal point or an exponent are floating point, on a stack of
their own:

    1.5E0 2E0 F* F.        \ 3.
    2E0 FSQRT F.           \ 1.4142135623731
    30E0 DEG>RAD FSIN F.   \ 0.5

### Saving your work

Words typed at the prompt are lost when ZeroForth ends. Put them in a file
instead: `EDIT myfirst` opens the editor on `myfirst.fs`; write your words,
press Ctrl+R to save and run the file, and Esc to go back to the prompt. Next
time, `INCLUDE myfirst.fs` loads them again, or put that line in
`startup.fs`.

### Finding your way

    WORDS              every word
    WORDS-LIKE FILE    words with FILE in their names
    HELP WORDS-LIKE    the glossary entry of a word
    APROPOS circle     glossary entries that mention circle
    SEE CUBE           how a word is made
    LOCATE CUBE        open the editor where CUBE is defined

---

## 3. The keyboard

The CardputerZero keyboard has letters, digits and a few special keys.
Everything else is on two layers:

- **sym** gives the symbols. Tap sym, then the key. Tap sym twice to lock the
  layer (for typing several symbols), and once more to unlock it. You can
  also hold sym down while pressing keys.
- **fn** gives the arrows and function keys in the same way.

The status bar shows SYM, FN, SHIFT, CAPS, CTRL and ALT while they are on.

### The sym layer

| | | | | |
|---|---|---|---|---|
| sym+1 `!` | sym+2 `@` | sym+3 `#` | sym+4 `$` | sym+5 `%` |
| sym+6 `^` | sym+7 `&` | sym+8 `*` | sym+9 `(` | sym+0 `)` |
| sym+Q `~` | sym+W `` ` `` | sym+E `_` | sym+R `-` | sym+T `+` |
| sym+Y `=` | sym+U `[` | sym+I `]` | sym+O `{` | sym+P `}` |
| sym+A `;` | sym+S `:` | sym+D `'` | sym+G `"` | sym+H `<` |
| sym+J `>` | sym+K `\` | sym+L `\|` | sym+V `,` | sym+B `.` |
| sym+N `/` | sym+M `?` | | | |

### The fn layer

| Keys | Give |
|---|---|
| fn+F, fn+X, fn+Z, fn+C | Up, Down, Left, Right |
| fn+K, fn+N | Home, End |
| fn+L, fn+M | Page Up, Page Down |
| fn+B, fn+Backspace | Insert, Delete |
| fn+1 to fn+0 | F1 to F10 |
| fn+O, fn+P | F11, F12 |
| fn+H | Help |
| fn+J | Screenshot |
| fn+A, fn+S, fn+D | Mute, volume down, volume up |
| fn+U, fn+I | Brightness down, up |
| fn+Q, fn+W, fn+E | Play/Pause, previous, next (for your programs: `K-PLAY` and so on) |

### At the prompt

| Keys | Do |
|---|---|
| Enter | Run the line |
| Up, Down | Earlier and later lines from the history |
| Tab | Complete the word before the cursor; Tab again for the next match |
| Left, Right, Ctrl+Left, Ctrl+Right | Move by a character or a word |
| Home or Ctrl+A, End or Ctrl+E | Start and end of the line |
| Backspace, Delete | Delete a character |
| Ctrl+K, Ctrl+U, Ctrl+W | Cut to the end, to the start, the word before |
| Ctrl+Y | Paste what was cut |
| Esc | Clear the line |
| Ctrl+L | Clear the screen |
| Page Up, Page Down | Scroll back through earlier output (Shift: a screen at a time) |
| Ctrl+C | Stop the running program |
| F2 | Text size: small, normal, large |
| F3 | View: text, split, graphics |
| F4 | Status bar on or off |
| fn+H | Help |
| Hold Esc | Leave ZeroForth |

These keys work everywhere, even while a program runs: fn+J (screenshot),
the volume and brightness keys, fn+H and Ctrl+C.

---

## 4. The screen

The screen is 320 by 170 pixels. It shows text, the graphics canvas, or both:

- **TEXT** shows the text console.
- **GRAPHICS** shows the canvas only.
- **n SPLIT** shows the canvas with n lines of text (1 to 12) at the bottom.

Drawing anything while the text screen is showing switches to `4 SPLIT`, so
you can draw from the prompt and see the result at once. A program that
switched to `GRAPHICS` returns to `4 SPLIT` when it ends, so the prompt and
any error message stay in view. F3 cycles through the three views by hand.

### Text

The console has three sizes (`FONT` or F2):

| `n FONT` | Cell | Columns |
|---|---|---|
| `0 FONT` | 5x8 pixels | 64 |
| `1 FONT` (default) | 6x12 | 53 |
| `2 FONT` | 8x16 | 40 |

`PAGE` clears it, `n m AT-XY` moves the cursor (column, row), `COLS` and
`ROWS` give its size, and `FG` and `BG` set the colours, taking `$RRGGBB`
numbers or colour names: `RED FG ." Warning" NORMAL`. `ATTR!` sets bold (1),
underline (2) and reverse (4). Text is UTF-8; box-drawing and block
characters are drawn crisply at every size.

The 2000 most recent lines are kept: Page Up and Page Down scroll back
through them.

### The status bar

The top line shows the number base (DEC, HEX, BIN, OCT), the depth of the
data stack (S:) and of the float stack (F: when not empty), RUN while a
program is running, COMPILE in the middle of a definition, the modifier keys
that are on, the battery and the time. `FALSE STATUS-BAR` or F4 hides it.

---

## 5. Files and the editor

### Loading source

    INCLUDE game.fs        load a file
    REQUIRE game.fs        load it unless it has been loaded already
    S" game.fs" INCLUDED   the same, with the name in a string

ZeroForth looks for a file in this order: the name as given; the directory of
the file being loaded; each directory in `$ZEROFORTH_PATH` (separated by
colons); `~/forth`, `~/forth/lib` and `~/forth/examples`; then the installed
`lib` and `examples` directories and `/usr/share/zeroforth` itself (so
`INCLUDE examples/snake.fs` always works). If the name has no ending, `.fs`,
`.fth`, `.4th` and `.f` are tried.

`LS`, `CD`, `PWD`, `MKDIR` and `CAT` work like their shell namesakes. `SH`
runs the rest of the line as a shell command (`SH ls -l`), and `SYSTEM` runs
a command from a string; `$?` is its exit status.

### The editor

`EDIT name` opens the full-screen editor on `name.fs` (the ending is added to
new names that have none). `EDIT` with no name opens the file and line of the
last error, or the last file edited. Line numbers, syntax colouring and the
cursor position are shown; F1 lists the keys.

| Keys | Do |
|---|---|
| Arrows, Home, End, PgUp, PgDn | Move (Home goes to the first character, then column 0) |
| Ctrl+Left, Ctrl+Right | Move by word |
| Ctrl+Up, Ctrl+Down | Top and bottom of the file |
| Shift+movement, or Ctrl+B then movement | Select |
| Ctrl+A | Select everything |
| Ctrl+X, Ctrl+C, Ctrl+V | Cut, copy, paste (the whole line when nothing is selected) |
| Ctrl+K, Ctrl+D | Cut the line, duplicate the line |
| Ctrl+Z, Ctrl+Y | Undo, redo |
| Ctrl+F, Ctrl+N, Ctrl+P | Find, next, previous |
| Ctrl+E | Replace all |
| Ctrl+G | Go to a line |
| Ctrl+L | Line numbers on or off |
| Insert | Overwrite mode |
| Tab | Two spaces |
| F2 | Text size |
| Ctrl+S | Save |
| Ctrl+O | Save under another name |
| Ctrl+R or F5 | Save, leave the editor and load the file |
| Esc or Ctrl+Q | Leave (asks about unsaved changes) |

**Ctrl+R** is the heart of the edit-run cycle: the file is saved and loaded.
If loading stops with an error in that file, the editor opens again at the
line, with the message at the bottom. Fix it and press Ctrl+R again.

Files are saved safely: the new text goes to a temporary file that then
replaces the old one. If ZeroForth is closed while the editor has unsaved
changes, they are kept in a copy named with a `~` on the end.

`LOCATE word` (or `VIEW word`) opens the editor at the definition of a word
loaded from a file.

### Startup

`~/forth/startup.fs` runs every time ZeroForth starts; `EDIT startup` changes
it. The first run makes one with some useful settings commented out.

---

## 6. Blocks

ZeroForth has the traditional block system too: numbered 1024-byte screens of
16 lines of 64 characters, kept in `~/forth/blocks.fb`.

    1 BEDIT          edit block 1
    1 LIST           show it
    1 LOAD           interpret it
    1 5 THRU         load blocks 1 to 5
    1 10 INDEX       the first line of blocks 1 to 10
    USE other.fb     use another block file

The block editor shows a whole block. It overwrites by default; Insert
switches to inserting. Ctrl+S saves, Ctrl+R saves and loads the block, PgUp
and PgDn move to the previous and next block, Ctrl+G goes to any block,
Ctrl+K clears a line, Ctrl+Y deletes it, Ctrl+O opens a new line, and Esc
leaves. `BLOCK`, `BUFFER`, `UPDATE`, `FLUSH` and the rest of the standard
block words are all there; eight buffers are kept in memory.

---

## 7. Graphics

The canvas is 320 by 170 pixels, with 0 0 at the top left. Colours are
`$RRGGBB` numbers; `RGB` and `HSV` make them and there are named colours
(`BLACK WHITE RED GREEN BLUE YELLOW CYAN MAGENTA ORANGE PURPLE PINK BROWN
GRAY DARK-GRAY LIGHT-GRAY NAVY TEAL OLIVE MAROON LIME SKY GOLD`).

    CLS                          clear to the PAPER colour
    RED COLOR                    the drawing colour
    10 10 PLOT                   a pixel
    0 0 319 169 LINE             a line
    20 20 100 50 RECT            a rectangle: x y width height
    20 20 100 50 FILL-RECT
    20 20 100 50 8 FILL-ROUND-RECT
    160 85 40 CIRCLE             centre and radius
    160 85 60 30 FILL-ELLIPSE
    10 10 60 10 35 60 FILL-TRIANGLE
    100 100 FLOOD                fill an area
    255 128 0 RGB COLOR          orange
    120 100 100 HSV COLOR        hue, saturation, value: green

`MOVETO` and `LINETO` draw connected lines, `POLYGON` and `FILL-POLYGON`
draw shapes stored as x y pairs, `BITMAP` draws one-bit images, `GSCROLL`
moves the whole canvas and `CLIP` limits drawing to a rectangle.

### Text on the canvas

    S" Score: 10" 4 4 DRAW-TEXT     the string's top left at 4 4
    3 GFONT 2 TEXT-SCALE            12x24 font, twice as big
    S" BIG" TEXT-WIDTH .            how wide it will be

`GFONT` chooses 5x8, 6x12, 8x16 or 12x24 letters; `TEXT-SCALE` enlarges them.
`TRUE TEXT-BACKGROUND` draws text on a box of the PAPER colour.

### Animation

While drawing a frame you usually don't want it shown half finished. `SHOW`
copies the canvas to the screen and stops automatic updates until the next
`SHOW`, or until the prompt returns:

    : FRAME ( -- )  CLS ( draw everything ) SHOW ;
    : RUN ( -- )  GRAPHICS BEGIN FRAME 20 MS KEY? UNTIL KEY DROP ;

`KEY?` and `EKEY?` let a loop check the keyboard without waiting, and
`KEY-DOWN?` tells whether a key is being held, for games.

### Images

    S" photo.png" LOAD-IMAGE VALUE PIC     PNG, JPEG, GIF or BMP
    PIC 0 0 DRAW-IMAGE
    PIC 10 10 64 64 DRAW-IMAGE-SCALED
    0 0 100 100 GRAB-IMAGE                 part of the canvas as an image
    PIC S" copy.png" SAVE-IMAGE
    S" canvas.png" SAVE-CANVAS
    SCREENSHOT                             what the screen shows, dated

Images keep their transparency. `IMAGE-PIXELS` gives the address of an
image's `$AARRGGBB` pixels, to read or change them with `L@` and `L!`.

### Turtle graphics

The turtle starts in the middle facing up and draws as it moves:

    CLS  4 0 DO 80 FD 90 RT LOOP      a square
    CLS  36 0 DO 100 FD 170 RT LOOP   a star

`FD` and `BK` move, `RT` and `LT` turn in degrees, `PU` and `PD` lift and
lower the pen, `HOME`, `SETXY` and `SETH` place it, `HEADING` and
`TURTLE-XY` read it, and `FFORWARD`, `FRIGHT` and `FLEFT` take floats for
accurate fractals (see `examples/turtle.fs`).

---

## 8. Sound

    440 500 TONE                     440 Hz for half a second, and wait
    440 500 SOUND                    queue it and carry on
    BEEP
    S" T120 O4 L8 CDEFGAB>C" PLAY    music
    S" CQ CQ DE N0CALL" MORSE        Morse code
    S" song.mp3" PLAY-FILE           WAV, MP3 or FLAC
    50 VOLUME  SILENCE

There are four **voices** (0 to 3). Notes queue up on the current voice and
play in the background, so a program carries on while they sound; the voices
play at the same time, for chords and accompaniment. `n VOICE` chooses the
voice, `WAVEFORM` its tone (`SQUARE-WAVE`, `SINE-WAVE`, `TRIANGLE-WAVE`,
`SAWTOOTH-WAVE`, `NOISE-WAVE`), `LOUDNESS` the level of the next notes, and
`SOUND-WAIT` waits until everything has played. fn+S and fn+D change the
master volume at any time.

### The music language

`PLAY` takes a string of notes and commands:

| Item | Meaning |
|---|---|
| `C D E F G A B` | A note; `#` or `+` after it is sharp, `-` flat |
| a number after a note | Its length: 1 whole, 2 half, 4 quarter, 8 eighth, 16... |
| `.` after a note | Half as long again (`..` for double-dotted) |
| `R` or `P` | A rest, with a length like a note |
| `N0` to `N96` | A note by number (`N0` is a rest) |
| `O0` to `O8` | Octave (`O4` holds middle C); `<` and `>` go down and up |
| `L` n | The length used when a note has none |
| `T` n | Tempo in quarter notes a minute (20 to 400) |
| `V` n | Volume, 0 to 15 |
| `W` n | Waveform, 0 to 4 |
| `ML`, `MN`, `MS` | Legato, normal, staccato |

Spaces, commas and `|` can be used for readability.

### Morse code

`MORSE` sends text in Morse at `WPM` words a minute (default 20) with a sine
tone at `CW-PITCH` (default 700 Hz). `FARNSWORTH` sets a slower overall speed
with the characters still sent at full speed, as many courses teach. Text
between `<` and `>` is sent as one prosign, so `<AR>` and `<SK>` work.
`MORSE-CODE` gives the dots and dashes of a character.
`examples/morse-trainer.fs` is a Koch-method trainer.

---

## 9. Hardware

The hardware words talk to the Linux drivers, so they need permission to use
the devices. If a word fails with "permission denied", add your user to the
group that owns the device (usually `gpio`, `i2c`, `spi` or `dialout`) and
log in again.

### GPIO

Pins are numbered by their GPIO line on `/dev/gpiochip0` (the Raspberry Pi's
BCM numbers). `GPIO-CHIP` chooses another chip.

    5 OUTPUT   5 HIGH   5 LOW   5 TOGGLE   TRUE 5 PIN!
    6 INPUT-PULLUP   6 PIN@ .        true when high
    5 RELEASE-PIN

### I2C

    I2C-SCAN                          a table of the devices that answer
    $44 I2C-PROBE .                   is anything at $44?
    $75 $68 I2C-REG@ .                read register $75 of device $68
    $00 $6B $68 I2C-REG!              write register $6B
    buf 2 $44 I2C-WRITE THROW         send bytes
    buf 6 $44 I2C-READ THROW          receive bytes

`I2C-WRITE-READ` does a register read with a repeated start, and `I2C-BUS`
chooses the bus (default 1). The Grove port can be switched between I2C and
serial use with `GROVE-I2C` and `GROVE-UART`, and its 5 V supply turned on
with `TRUE GROVE-POWER`. `examples/i2c.fs` reads an SHT30 sensor.

### SPI

    0 0 SPI-OPEN THROW      /dev/spidev0.0
    0 SPI-MODE  1000000 SPI-SPEED
    buf 4 SPI-XFER THROW    send 4 bytes; the replies replace them

### Serial ports

`SERIAL-OPEN` opens a port as a file in raw mode (8 data bits, no parity, one
stop bit), so the file words read and write it:

    S" /dev/ttyUSB0" 9600 SERIAL-OPEN THROW VALUE RIG
    S" FA;" RIG WRITE-FILE THROW
    PAD 40 RIG READ-FILE THROW PAD SWAP TYPE

`READ-FILE` waits up to half a second for data; `READ-AVAILABLE` and
`FILE-READY?` never wait. `SERIAL-BAUD` changes the speed, and `SERIAL-DTR`
and `SERIAL-RTS` set the control lines (handy for PTT or CW keying).

### Infrared

    $04 $08 IR-NEC THROW      send an NEC remote-control code (address, command)
    IR-RECEIVE IF H. THEN     a received code, if one has arrived

`IR-SEND` sends raw mark and space timings, `IR-CARRIER` sets the carrier
frequency and `IR-DEVICES` the LIRC devices. See `examples/ir-remote.fs`.

### Power and sensors

    BATTERY .         charge in percent (-1 if unknown)
    BATTERY-MV .      battery voltage in millivolts
    CHARGING? .
    CPU-TEMP .        thousandths of a degree Celsius
    60 BACKLIGHT      screen brightness in percent
    IMU? .            is there a motion sensor?
    ACCEL F. F. F.    acceleration in m/s2 (x y z, z on top)
    GYRO F. F. F.     rotation in radians a second

`examples/level.fs` is a spirit level and `examples/sysinfo.fs` a status
display.

---

## 10. Networking

Network connections are files: use `READ-LINE`, `READ-FILE`, `WRITE-LINE`,
`WRITE-FILE`, `READ-AVAILABLE` and `CLOSE-FILE` on them.

    S" example.com" 80 TCP-CONNECT THROW VALUE WEB
    S\" GET / HTTP/1.0\r\nHost: example.com\r\n\r\n" WEB WRITE-FILE THROW
    PAD 200 WEB READ-LINE THROW DROP PAD SWAP TYPE
    WEB CLOSE-FILE THROW

`TCP-LISTEN` and `TCP-ACCEPT` make a server; `UDP-OPEN`, `UDP-SEND` and
`UDP-RECV` exchange datagrams (broadcasts allowed). `HOSTNAME` and
`IP-ADDRESS` describe the machine. `TCP-CONNECT` gives up after ten seconds,
and Ctrl+C interrupts `TCP-ACCEPT`.

`lib/rigctl.fs` uses this to control a radio through Hamlib's `rigctld`:

    REQUIRE rigctl.fs
    S" localhost" 4532 RIG-OPEN
    RIG-FREQ@ .MHZ   7030000 RIG-FREQ!   S" CW" 500 RIG-MODE!

---

## 11. Multitasking

Tasks are cooperative: each runs until it waits, then the next one gets a
turn. A task gives others their turn in `PAUSE`, `MS`, `KEY`, `EKEY`,
`ACCEPT`, `SOUND-WAIT` and `STOP`. Tasks keep running while the prompt waits
for you to type.

    TASK TICKER
    : START ( -- )  TICKER ACTIVATE  BEGIN BEEP 1000 MS AGAIN ;
    START
    .TASKS          list the tasks
    TICKER SLEEP    pause it        TICKER WAKE   resume it
    TICKER KILL     end it

`ACTIVATE` runs the rest of the definition in the task and returns at once.
The task starts with empty stacks, so pass it numbers in variables.
Each task has its own stacks, `BASE`, `PAD`, number-output buffer and
exception handler; `USER` makes more per-task variables. An error in a task
ends that task with a message; the rest of the system carries on. A task
that loops without waiting holds everything up, so put a `PAUSE` in long
loops. A task that only calls `PAUSE` still runs at full speed: waiting tasks
sleep only when no other task has work to do. `examples/clock.fs` keeps a clock ticking while you work.

---

## 12. Errors and debugging

An error stops the program, clears the stacks and shows a message. At the
prompt the word at fault is underlined; in a file you see the file name, the
line number and the line itself:

    game.fs:12: SQUARRE ? undefined word
      10 SQUARRE
         ^^^^^^^

Errors raised in a file opened from the editor take you back to the editor
at that line.

`CATCH` and `THROW` handle errors in your own programs:

    : SAFE-DIVIDE ( a b -- q )  ['] / CATCH IF 2DROP 0 THEN ;

Some common codes (`n ERROR>TEXT TYPE` prints any of them):

| Code | Meaning |
|---|---|
| -1, -2 | `ABORT`, `ABORT"` |
| -3, -4 | Stack overflow, stack underflow |
| -5, -6 | Return stack overflow, underflow (often endless recursion) |
| -9 | Invalid memory address |
| -10 | Division by zero |
| -13 | Undefined word |
| -14 | Interpreting a compile-only word |
| -28 | Interrupted by Ctrl+C |
| -38 | File not found |
| -512 - errno | A system error, for example -514 "No such file or directory" |
| -2048 | No such device, or the hardware is not available |
| -2049 | I2C transfer failed |
| -2050 | No audio device |
| -2051 | Image could not be loaded |
| -2052 | Invalid task (for example `STOP` in the main task) |
| -2053 | Word has no source location (`LOCATE`) |
| -2054 | The file ended inside a definition (a missing `;`) |

Faults that would crash other programs, such as `0 @`, become errors you can
catch. Ctrl+C interrupts loops, waits, shell commands and network waits.

### Tools

    .S          the data stack          F.S   the float stack
    SEE word    the definition rebuilt from the compiled code
    LOCATE word open the source in the editor
    addr n DUMP memory in hexadecimal
    ' word >NAME ID.   names from execution tokens

`MARKER name` makes a word that forgets everything defined after it
(`MARKER --game--`, load, test, `--game--`, edit, load again).

---

## 13. Examples and libraries

The examples are in `~/forth/examples` (your own copies) and
`/usr/share/zeroforth/examples`. Load one with `INCLUDE examples/name.fs`;
most start at once and stop with a key.

| Example | What it shows |
|---|---|
| `hello.fs` | First steps: definitions, loops, decisions, colour |
| `bounce.fs` | The smallest animation |
| `mandelbrot.fs` | The Mandelbrot set in fixed-point arithmetic; `SEAHORSE` zooms in |
| `plasma.fs` | A colour plasma from sine tables |
| `starfield.fs` | Flying through stars; Up and Down change the speed |
| `turtle.fs` | Spirals, a Koch snowflake, trees and flowers |
| `life.fs` | Conway's Game of Life, with a glider gun |
| `snake.fs` | The game, with W A S D or the arrows |
| `dodge.fs` | Dodge the falling rocks: the game built in the tutorial book; `DODGE` |
| `clock.fs` | An analogue clock running as a background task |
| `music.fs` | Four voices, the waveforms and a drum track |
| `morse-trainer.fs` | A Koch-method Morse trainer: `TRAIN` |
| `grid.fs` | Maidenhead locators: distances, headings and a compass |
| `rig.fs` | A frequency display and tuning knob for a radio, by `rigctld` or CI-V |
| `sysinfo.fs` | Battery, temperature, memory, network |
| `level.fs` | A spirit level with the motion sensor |
| `blink.fs` | GPIO: blink an LED in the background, read a button |
| `i2c.fs` | Scan the bus and read an SHT30 temperature sensor |
| `ir-remote.fs` | Send TV remote codes and show received ones |

The library in `/usr/share/zeroforth/lib` is loaded with `REQUIRE`:

| Library | Words |
|---|---|
| `maidenhead.fs` | `LATLON>GRID`, `GRID>LATLON`, `GRID-DISTANCE`, `GRID-BEARING`, `.PATH` |
| `rigctl.fs` | Hamlib `rigctld`: `RIG-OPEN`, `RIG-FREQ@`, `RIG-FREQ!`, `RIG-MODE@`, `RIG-MODE!`, `RIG-PTT!`, `RIG-STRENGTH@`, `.MHZ` |
| `civ.fs` | Icom CI-V: `CIV-OPEN`, `CIV-FREQ@`, `CIV-FREQ!`, `CIV-MODE@`, `CIV-MODE!` |

Your own libraries can go in `~/forth/lib`.

---

## 14. The system in detail

### Data

- Cells are 64 bits; characters are bytes; addresses are real machine
  addresses. Double numbers are 128 bits.
- Floats are IEEE 754 doubles on a separate float stack of 4096 entries.
- The data and return stacks of the main task hold 65536 cells each; tasks
  made with `TASK` have 4096 cells and 256 floats. The stacks are guarded:
  overflowing or underflowing them is an error, not a crash.
- The dictionary is 32 MB (`--dict` changes it); `UNUSED` tells what is left.
  `ALLOCATE` takes memory from the system heap.
- Division is symmetric (rounds towards zero), as on most current Forths:
  `ENVIRONMENT? FLOORED` gives false. `FM/MOD` gives floored division.

### Numbers

| Input | Means |
|---|---|
| `123`, `-5` | A number in the current `BASE` |
| `#123` or `&123`, `$FF`, `%1010` | Decimal, hexadecimal, binary, whatever `BASE` is |
| `0x1F` | Hexadecimal |
| `'a'` | A character code |
| `10.` | A double number (a trailing point) |
| `1.5`, `1e3`, `-2.5E-3` | A float (in decimal `BASE`) |

### Names

Names are not case sensitive and may be up to 255 characters long. Words
are found through a hash table, so loading large programs stays fast.

### Implementation

ZeroForth is written in C. The inner interpreter is indirect-threaded code
with the top of the stack kept in a register; most words are primitives in
C. The rest of the system (the outer interpreter, `CATCH` and `THROW`,
`QUIT`, the number output words and more) is written in Forth in
`src/forth/kernel.fs`, compiled at start-up. The help text and this
glossary are built into the program.

### Forth 2012 compliance

ZeroForth implements every word of the Core, Core Extensions, Block, Double
Number, Exception, Facility, File Access, Floating Point, Locals, Memory
Allocation, Programming Tools, Search Order and String word sets, and their
extensions, except the assembler words (`CODE`, `;CODE`, `ASSEMBLER`) and
`EDITOR`. It passes the Forth 2012 test suite in all of these word sets,
and the floating-point suite including Paranoia. Implementation-defined
values can be read with `ENVIRONMENT?` (`MAX-N`, `/PAD`, `/HOLD`,
`STACK-CELLS`, `FLOATING-STACK`, `#LOCALS` and the rest).

---

## 15. Building from source

You need CMake 3.16 or newer and a C11 compiler. The desktop build uses SDL2
for its window (`-DZF_SDL=OFF` leaves it out).

    cmake -S . -B build
    cmake --build build -j
    ctest --test-dir build --output-on-failure

The tests (`tests/run-tests.sh`) run the Forth 2012 suite, the
floating-point suite, ZeroForth's own tests and a check that every example
and library loads. `ZF_RUNNER` runs them under an emulator:

    ZF_RUNNER="qemu-aarch64 -L /usr/aarch64-linux-gnu" tests/run-tests.sh build-arm64/zeroforth

### For the CardputerZero

    cmake -S . -B build-arm64 -DCMAKE_TOOLCHAIN_FILE=cmake/aarch64-linux-gnu.cmake
    cmake --build build-arm64 -j --target deb

This needs the `gcc-aarch64-linux-gnu` cross compiler. The package
(`build-arm64/dist/zeroforth_1.0.1-1_arm64.deb`) installs the program in
`/usr/bin`, the launcher entry and icon under `/usr/share/APPLaunch`, the
library and examples in `/usr/share/zeroforth`, and the documentation in
`/usr/share/doc/zeroforth`. Building on the device itself works too; the
device build is chosen automatically on arm64.

### CMake options

| Option | Default | Meaning |
|---|---|---|
| `ZF_DEVICE` | on for arm64 | Framebuffer and evdev keyboard (the CardputerZero) |
| `ZF_SDL` | on | The SDL window for desktop builds |
| `ZF_STUB_UI` | off | Build only the Forth core with the terminal console |
| `ZF_DATA_DIR` | `/usr/share/zeroforth` | Where the library and examples are installed |
| `ZF_DEB_REVISION` | 1 | Debian package revision |

### Headless testing

`--headless --script keys.txt --shots dir` runs the screen front end without
a display, typing from a script and saving screenshots, which is how the
screenshots in this repository were made. The script has one command per
line: `wait MS`, `type TEXT`, `line TEXT` (type it and press Enter), `key
NAME` (with optional `ctrl+`, `shift+` or `alt+`), `shot FILE.png` and
`quit`.

---

ZeroForth is released under the MIT licence. Copyright 2026 Paul Stoetzer,
N8HM.
