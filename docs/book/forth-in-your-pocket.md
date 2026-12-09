# Forth in Your Pocket

*A ZeroForth tutorial for the M5Stack CardputerZero*

By Paul Stoetzer, N8HM · December 2026

## Contents

- [Preface](#preface)
- [Chapter 1. Hello, CardputerZero](#chapter-1-hello-cardputerzero)
- [Chapter 2. The Stack](#chapter-2-the-stack)
- [Chapter 3. Words of Your Own](#chapter-3-words-of-your-own)
- [Chapter 4. Decisions](#chapter-4-decisions)
- [Chapter 5. Loops](#chapter-5-loops)
- [Chapter 6. Remembering Things](#chapter-6-remembering-things)
- [Chapter 7. Memory, Arrays and Structures](#chapter-7-memory-arrays-and-structures)
- [Chapter 8. Text and Numbers](#chapter-8-text-and-numbers)
- [Chapter 9. Reading the Keyboard](#chapter-9-reading-the-keyboard)
- [Chapter 10. Keeping Your Work](#chapter-10-keeping-your-work)
- [Chapter 11. Floating Point](#chapter-11-floating-point)
- [Chapter 12. Forth's Power Tools](#chapter-12-forths-power-tools)
- [Chapter 13. Graphics](#chapter-13-graphics)
- [Chapter 14. Turtle Graphics and Recursion](#chapter-14-turtle-graphics-and-recursion)
- [Chapter 15. Sound, Music and Morse](#chapter-15-sound-music-and-morse)
- [Chapter 16. Writing a Game](#chapter-16-writing-a-game)
- [Chapter 17. Doing Several Things at Once](#chapter-17-doing-several-things-at-once)
- [Chapter 18. Talking to Hardware](#chapter-18-talking-to-hardware)
- [Chapter 19. Networking](#chapter-19-networking)
- [Chapter 20. Projects for Radio Amateurs](#chapter-20-projects-for-radio-amateurs)
- [Chapter 21. When Things Go Wrong](#chapter-21-when-things-go-wrong)
- [Chapter 22. How Forth Works](#chapter-22-how-forth-works)
- [Appendix A. Keyboard Reference](#appendix-a-keyboard-reference)
- [Appendix B. Words by Topic](#appendix-b-words-by-topic)
- [Appendix C. Error Codes](#appendix-c-error-codes)
- [Appendix D. Answers to the Exercises](#appendix-d-answers-to-the-exercises)


## Preface

This book teaches you to program in Forth on the M5Stack CardputerZero, using ZeroForth. You need no programming experience; programmers will simply move faster. By the end you will write games, draw fractals, play music, read sensors, talk to the network and control a radio, all from the little keyboard in your hand.

### What Forth is

Forth is a programming language that you talk to. You type a word, press Enter, and it runs at once. There is no separate compile step and no waiting.

Forth is built from **words**. A word is a command with a name, such as `DUP` or `CIRCLE`. You make new words out of old ones, and your words become part of the language, as good as the built-in ones. A Forth program is a vocabulary for its job.

Forth passes numbers between words on a **stack**, a pile where the last number in is the first one out. Learning to think in terms of the stack is the one new idea Forth asks of you. Chapter 2 covers it slowly.

Forth was created by Chuck Moore around 1970 to control telescopes, and it has run spacecraft, instruments and countless small machines since. It suits a pocket computer: small, fast, and close to the hardware.

### What ZeroForth is

ZeroForth is a complete Forth-2012 system made for the CardputerZero. Besides the standard language it has:

- a line editor with history, completion and clear error messages;
- a full-screen editor that runs your program with one key and takes you back to any error;
- help for every word, built in;
- colour graphics, turtle graphics and animation on the 320 by 170 screen;
- four-voice sound, a music language and Morse code;
- words for GPIO pins, I2C, SPI, serial ports, infrared, the battery and the motion sensor;
- networking, and tasks that run in the background while you type.

ZeroForth also runs in an ordinary terminal. If you log in to the CardputerZero over SSH from a computer, typing `zeroforth` gives you the same system with a full-size keyboard.

### How this book is organised

- **Chapters 1 to 12** teach the Forth language: the stack, new words, decisions, loops, memory, text, files, floating point and Forth's more powerful tools.
- **Chapters 13 to 20** cover what makes ZeroForth special on the CardputerZero: graphics, turtle graphics, sound, a complete game, multitasking, hardware, networking and projects for radio amateurs.
- **Chapters 21 and 22** show how to find mistakes and how Forth works inside.
- **The appendices** hold the keyboard reference, a list of words by topic, the error codes and the answers to the exercises.

Read the first five chapters in order. After that, dip into whatever interests you.

### Conventions

Type every example. Forth is learned through the fingers, and the examples are short.

Examples show a line as it appears on the screen. When you press Enter, ZeroForth prints its answer on the same line, followed by `ok`:

```
2 3 + .  5  ok
```

Here you type `2 3 + .` and press Enter; ZeroForth prints `5` and then `ok`. Longer listings that you type into the editor are shown without answers.

Forth words appear in `CODE` type and usually in capitals. ZeroForth does not care about case, so `dup`, `Dup` and `DUP` are the same word.

A comment in parentheses such as `( n1 n2 -- sum )` is a **stack diagram**: what a word takes from the stack and what it leaves. Chapter 2 explains them.

Keys are written as on the keyboard. **sym+S** means tap the sym key, then S, which types a colon. **fn+F** means tap fn, then F, which is the Up arrow. **Ctrl+R** means hold Ctrl and press R. Chapter 1 explains the keyboard, and Appendix A lists every key.

Each chapter ends with exercises. The answers are in Appendix D, but try first: getting stuck and finding your way out is how Forth sinks in.

## Chapter 1. Hello, CardputerZero

In this chapter you start ZeroForth, type your first commands, learn the keyboard and find the built-in help.

### Starting ZeroForth

Choose **ZeroForth** in the launcher. After a moment the screen shows:

```
ZeroForth 1.0.1  Forth-2012 for CardputerZero
32637 KB free.  HELP for help, fn+H keys.
```

The top line is the **status bar**. `DEC` means numbers are decimal, `S:0` means the stack is empty, and the time and battery charge sit at the right. Below the banner, a block cursor waits for you to type.

### Your first words

Type `2 3 + .` and press Enter:

```
2 3 + .  5  ok
```

You gave ZeroForth four words, separated by spaces. `2` and `3` put numbers on the stack, `+` added them, and `.` (a full stop, pronounced "dot") printed the answer. `ok` means the whole line ran without trouble.

Spaces matter. Forth splits a line at its spaces and treats each piece as a word, so `3+` is one word, not two. Put at least one space between every pair of words.

Now try some text:

```
." Hello, CardputerZero!"  Hello, CardputerZero! ok
```

`."` (dot-quote) prints everything up to the next quote mark. The space after `."` is required, because `."` is a word like any other.

### Typing symbols

The CardputerZero keyboard has letters and digits but no symbol keys. Symbols live on the **sym layer**: tap **sym**, then a key. Forth uses symbols constantly, so learn these first:

| Symbol | Keys | Used for |
| --- | --- | --- |
| `.` | sym+B | print a number |
| `:` `;` | sym+S, sym+A | start and end a new word |
| `"` | sym+G | text |
| `(` `)` | sym+9, sym+0 | comments and stack diagrams |
| `+` `-` `*` `/` | sym+T, sym+R, sym+8, sym+N | arithmetic |
| `@` `!` | sym+2, sym+1 | read and write memory |
| `=` `<` `>` | sym+Y, sym+H, sym+J | comparisons |
| `'` `\` `?` | sym+D, sym+K, sym+M | tick, comment, question |

There are three ways to use sym. Tap it once for one symbol. Hold it down while you press several keys. Tap it twice to lock it on, and once more to unlock. The status bar shows `SYM` while the layer is active.

A second layer, **fn**, holds the arrows and function keys. **fn+F**, **fn+X**, **fn+Z** and **fn+C** are Up, Down, Left and Right. Appendix A has both layers in full.

### When something goes wrong

Type a word that does not exist:

```
2 3 SUM
    ^^^ SUM ? undefined word
```

ZeroForth underlines the word it did not understand and says why. Nothing is broken: the stack is emptied and you can carry on. Most mistakes in Forth are like this, quick to make and quick to fix.

Another common message is `stack underflow`. It means a word wanted a number from the stack and found none, as when you type `.` on its own.

### Editing the line

Before you press Enter you can fix what you typed:

- **Backspace** deletes the character before the cursor.
- **Left** and **Right** (fn+Z, fn+C) move along the line.
- **Up** and **Down** (fn+F, fn+X) bring back earlier lines, so you can run them again or correct them.
- **Tab** completes a word: type `WORDS-L` and press Tab.
- **Esc** clears the whole line.

### Getting help

ZeroForth has more than 800 words, and every one is described in the built-in glossary:

```
HELP BEEP
BEEP ( -- ) sound
A short beep.
 ok
```

The rest of the help system:

- `HELP` on its own, or **fn+H** at any time, opens a quick reference with the keyboard map. Esc closes it.
- `APROPOS circle` lists every entry that mentions circles.
- `WORDS` lists every word, and `WORDS-LIKE CIRCLE` only those with CIRCLE in their names.
- `SEE word` shows how a word is made. You will meet it in Chapter 3.

### The screen

Three function keys change the screen:

- **F2** (fn+2) switches the text between small, normal and large.
- **F3** (fn+3) switches between text, graphics and a split view of both. Chapter 13 explains the views.
- **F4** (fn+4) hides or shows the status bar.

Text that scrolls off the top is kept. **PgUp** and **PgDn** (fn+L, fn+M) scroll back through it. **Ctrl+L** clears the screen.

A few keys work at any time, even while a program runs: **fn+J** saves a screenshot in `~/forth/screenshots`, **fn+S** and **fn+D** change the volume, and **fn+U** and **fn+I** change the brightness.

### Leaving

Type `BYE`, or hold **Esc** for a little over a second. Anything you typed at the prompt is forgotten when ZeroForth ends; Chapter 10 shows how to keep your work in files.

### Using a computer keyboard

The CardputerZero runs Linux. If you log in to it from a computer with SSH, typing `zeroforth` starts the same system in your terminal window, with a full keyboard and colour. Everything in this book works there too, except that graphics need the CardputerZero's own screen.

### Exercises

1. Work out 17 + 25, 100 − 37, 12 × 12 and 99 ÷ 9. (Multiplication is `*`, division `/`.)
2. Print your name with `."`.
3. What happens if you type `2 3+ .` without the space before `+`? Why?
4. Use `WORDS-LIKE` to find the words with CIRCLE in their names, then `HELP` to find out what one of them does.
5. Find a word that makes a sound, and try it.

## Chapter 2. The Stack

Every Forth word takes its inputs from the stack and leaves its results there. Once the stack feels natural, the rest of Forth is easy.

### A pile of numbers

Think of a pile of plates. You put a plate on top, and you take the top plate off. The plate you put down last is the first one you pick up.

Forth's stack works the same way with numbers. Typing a number puts it on top. A word like `+` takes the top two numbers off, adds them, and puts the sum back.

`.S` shows the stack without changing it. Watch it as you type:

```
1 2 3 .S  <3> 1 2 3  ok
+ .S  <2> 1 5  ok
* .S  <1> 5  ok
.  5  ok
```

`<3>` is the number of items, and the top of the stack is on the right. `+` added the top two numbers, 2 and 3. `*` multiplied 1 by 5, and `.` took the 5 off and printed it. The status bar's `S:` counter shows the depth at all times.

### Arithmetic without brackets

In Forth the operator comes after its numbers. This is called **postfix** notation, and it needs no brackets because the order of the words is the order of the work.

To work out 2 + 3 × 4, do the multiplication first, then the addition:

```
2 3 4 * + .  14  ok
```

To work out (3 + 4) × 5, add first:

```
3 4 + 5 * .  35  ok
```

Read a Forth calculation from left to right, as a list of instructions: "put 3, put 4, add, put 5, multiply, print".

### The arithmetic words

| Word | Stack | Does |
| --- | --- | --- |
| `+` | ( n1 n2 -- sum ) | adds |
| `-` | ( n1 n2 -- diff ) | subtracts n2 from n1 |
| `*` | ( n1 n2 -- prod ) | multiplies |
| `/` | ( n1 n2 -- quot ) | divides n1 by n2 |
| `MOD` | ( n1 n2 -- rem ) | the remainder of n1 / n2 |
| `/MOD` | ( n1 n2 -- rem quot ) | both at once |
| `NEGATE` | ( n -- -n ) | changes the sign |
| `ABS` | ( n -- u ) | removes the sign |
| `MIN` `MAX` | ( n1 n2 -- n ) | the smaller or larger |

The order matters for `-` and `/`: `10 3 -` is 10 minus 3, and `10 3 /` is 10 divided by 3.

These are whole numbers, so division drops the fraction. ZeroForth rounds towards zero, and the remainder takes the sign of the number divided:

```
7 2 / .  7 2 MOD .  3 1  ok
-7 2 / .  -7 2 MOD .  -3 -1  ok
```

Chapter 11 introduces floating-point numbers for when you need fractions. Often you don't: Forth programmers scale instead. `*/` multiplies and then divides, keeping full precision in between. To take 15 percent of 150:

```
150 15 100 */ .  22  ok
```

### How big a number?

ZeroForth numbers are 64 bits wide. The largest is 9223372036854775807, a little over nine billion billion. Go past it and the number wraps around to the most negative value without any warning:

```
9223372036854775807 1 + .  -9223372036854775808  ok
```

You will rarely come near this limit, but it is worth knowing it exists.

### Rearranging the stack

Often the numbers on the stack are in the wrong order, or you need one of them twice. A handful of words rearrange the stack:

| Word | Before | After | Does |
| --- | --- | --- | --- |
| `DUP` | 1 2 | 1 2 2 | copies the top |
| `DROP` | 1 2 | 1 | throws away the top |
| `SWAP` | 1 2 | 2 1 | exchanges the top two |
| `OVER` | 1 2 | 1 2 1 | copies the second to the top |
| `ROT` | 1 2 3 | 2 3 1 | brings the third to the top |
| `-ROT` | 1 2 3 | 3 1 2 | sends the top down to third |
| `NIP` | 1 2 | 2 | throws away the second |
| `TUCK` | 1 2 | 2 1 2 | copies the top under the second |

Try each one with `.S` until you can predict the result. These eight words are most of what you need.

Some words work on pairs: `2DUP`, `2DROP`, `2SWAP` and `2OVER` treat the top two items as one unit. `DEPTH` gives the number of items on the stack, and `n PICK` copies the item n places down (`0 PICK` is `DUP`, `1 PICK` is `OVER`).

With these words you can square a number without typing it twice, `5 DUP *`, or add the squares of two numbers:

```
3 4 DUP * SWAP DUP * + .  25  ok
```

Follow it step by step: `3 4`, then `DUP *` makes `3 16`, `SWAP` makes `16 3`, `DUP *` makes `16 9`, and `+` makes `25`.

### Stack diagrams

Forth programmers describe a word by what it does to the stack, in a comment called a **stack diagram**:

```
SWAP ( x1 x2 -- x2 x1 )
```

The part before `--` is what the word takes, with the top of the stack on the right. The part after is what it leaves. The names hint at the kind of value:

| Name | Means |
| --- | --- |
| n | a signed number |
| u | an unsigned (never negative) number |
| x | any value |
| flag | a true/false value (Chapter 4) |
| c-addr u | a string: its address and length (Chapter 8) |
| addr | a memory address (Chapter 7) |

Every glossary entry starts with its stack diagram, so `HELP OVER` shows `OVER ( x1 x2 -- x1 x2 x1 )`. You will write stack diagrams for your own words from the next chapter on.

### Exercises

1. Write Forth for (3 + 4) × (5 − 2), and for 100 − (6 × 7).
2. What does `1 2 3 ROT ROT` leave? Check with `.S`.
3. `NIP` is the same as `SWAP DROP`. Find a two-word sequence that does the same as `TUCK`.
4. Find words that turn `1 2 3` into `3 2 1`.
5. With 3 and 4 on the stack, work out 3² − 4² without typing 3 or 4 again.
6. Use `*/` to find 2/3 of 900, and 7 percent of 4250.

## Chapter 3. Words of Your Own

You program Forth by adding words to it. A word you define works exactly like a built-in one, and it can be used to build the next word.

### Your first definition

A **colon definition** gives a name to a sequence of words:

```
: SQUARE ( n -- n*n )  DUP * ;  ok
7 SQUARE .  49  ok
```

`:` starts the definition and takes the next word, `SQUARE`, as its name. Everything up to `;` is the body. Forth doesn't run the body now; it compiles it and keeps it for later.

The `( n -- n*n )` is a stack diagram in a comment. Forth skips it, but it tells you and your readers what the word does. Write one for every word.

`:` and `;` are words, so they need spaces around them like any other word. `:SQUARE` is one word that Forth doesn't know.

### Building on your words

Your new word can be used inside the next definition:

```
: CUBE ( n -- n^3 )  DUP SQUARE * ;  ok
3 CUBE .  27  ok
```

A definition can span several lines. When you press Enter before the `;`, ZeroForth answers `compiled` instead of `ok` and waits for the rest:

```
: CUBE ( n -- n^3 )  compiled
  DUP SQUARE * ;  ok
```

A word can print as well as calculate. `."` prints the text up to the next `"`, and `CR` starts a new line:

```
: GREET ( -- )  CR ." Hello from the Cardputer!" ;  ok
GREET
Hello from the Cardputer! ok
```

Note the space after `."`: it is a word too, and the space separates it from the text. Other useful output words are `SPACE`, `n SPACES` and `c EMIT`, which prints the character with code c.

### Comments

Forth has two kinds of comment:

```
( this is a comment, up to the closing bracket )
\ this is a comment to the end of the line
```

Both `(` and `\` are words, so each needs a space after it. Use `\` for notes in your files, and `( ... )` for stack diagrams.

### Small words that read well

Good Forth words are short, and the best programs read almost like English. Here are temperature conversions, using `*/` from Chapter 2:

```
: F>C ( f -- c )  32 - 5 9 */ ;
: C>F ( c -- f )  9 5 */ 32 + ;
212 F>C .  100  ok
-40 F>C .  -40  ok
100 C>F .  212  ok
```

And units of time, each built on the one before:

```
: MINUTES ( n -- seconds )  60 * ;
: HOURS ( n -- seconds )  MINUTES MINUTES ;
2 HOURS 30 MINUTES + .  9000  ok
```

`HOURS` multiplies by 60 twice. Once `MINUTES` is tested, you can trust it inside `HOURS`.

### Factoring

Splitting a problem into small words is called **factoring**, and it is the most important skill in Forth. A short word is easy to test, easy to name and easy to reuse.

Work like this: write one small word, try it at the prompt, then build the next word on it. If a definition doesn't fit on one line of the screen, it probably does two jobs, and should be two words.

Names matter more in Forth than in most languages, because the names are the program. Forth programmers follow some habits:

| Pattern | Means | Examples |
| --- | --- | --- |
| `.thing` | prints something | `.S`, `.MHZ` |
| `thing?` | answers yes or no | `KEY?`, `ALIVE?` |
| `a>b` | converts a to b | `F>C`, `DEG>RAD` |
| `thing@` and `thing!` | reads or sets something | `RIG-FREQ@`, `RIG-FREQ!` |

A name can be any characters except a space, up to 255 of them. Case doesn't matter, so `square`, `Square` and `SQUARE` are the same word.

### The dictionary

Every word, built-in or yours, lives in the **dictionary**. When you type a word, Forth looks it up, newest first. If it isn't there, Forth tries to read it as a number, and if that fails too you get `? undefined word`.

If you define a word whose name already exists, the new word hides the old one. ZeroForth tells you so:

```
: SQUARE ( n -- n*n )  DUP * ." (squared) " ;  redefined SQUARE  ok
4 SQUARE .  (squared) 16  ok
3 CUBE .  27  ok
```

`CUBE` didn't print anything, because it was compiled with the old `SQUARE`. A compiled word keeps the words it was built from. To use the new `SQUARE`, you would define `CUBE` again.

Watch for the `redefined` message with built-in names. ZeroForth has short words such as `LINE`, `CELL`, `RIGHT` and `VIEW`, and hiding one of them can break programs you load later. Pick another name, or check first with `HELP name`.

The message is only a warning. `WARNINGS OFF` turns it off, and `WARNINGS ON` brings it back. Loading the same file again stays quiet, because redefining your own words is how you fix them.

### Looking inside: SEE

`SEE` shows how a word is made, rebuilt from its compiled code:

```
SEE CUBE
: CUBE DUP SQUARE * ;  ok
```

For a word loaded from a file, `SEE` adds the file and line, such as `\ myfile.fs:3`. Many built-in words are written in C, and `SEE` says so: `SEE TYPE` gives `TYPE is built in (C)`.

### Starting again: MARKER

Words you define stay until ZeroForth ends. `MARKER` makes an undo point: running the marker forgets itself and everything defined after it.

```
MARKER --play--  ok
: JUNK  1 2 3 ;  ok
--play--  ok
JUNK
^^^^ JUNK ? undefined word
```

The dashes are just part of the name, a habit that makes markers easy to spot. Chapter 10 shows how markers help when you reload a program from a file.

### Exercises

1. Define `TRIPLE ( n -- 3n )`, then use it with `SQUARE` to work out (3 × 5)².
2. Define `AREA` and `PERIMETER`, which each take the width and height of a rectangle.
3. Define `KM>MILES` and `MILES>KM` using `*/`. A mile is 1609 metres.
4. Define `DAYS` using `HOURS`, and find the number of seconds in a week.
5. Define `SUM-OF-SQUARES ( a b -- a²+b² )` using `SQUARE`.
6. Make a marker, define two words, run the marker, and check with `WORDS-LIKE` that the words are gone.

## Chapter 4. Decisions

A program decides what to do by testing a condition and choosing a path. In Forth the test leaves a **flag** on the stack, and `IF` uses it.

### True and false

A comparison takes two numbers and leaves a flag: -1 for true, 0 for false.

```
5 3 > .  -1  ok
3 5 > .  0  ok
4 4 = .  -1  ok
```

Why -1? In binary, -1 has every bit set, which makes the logic words in this chapter work neatly. `TRUE` and `FALSE` are constants for -1 and 0.

| Word | Stack | True when |
| --- | --- | --- |
| `=` `<>` | ( n1 n2 -- flag ) | equal, not equal |
| `<` `>` | ( n1 n2 -- flag ) | n1 is less, greater |
| `<=` `>=` | ( n1 n2 -- flag ) | less or equal, greater or equal |
| `0=` `0<>` | ( n -- flag ) | n is zero, not zero |
| `0<` `0>` | ( n -- flag ) | n is negative, positive |
| `WITHIN` | ( n lo hi -- flag ) | lo ≤ n < hi |

`WITHIN` includes its low limit but not its high one. `5 0 10 WITHIN` is true, and so is `0 0 10 WITHIN`, but `10 0 10 WITHIN` is false.

### IF and THEN

`IF` takes a flag. When the flag is true, the words between `IF` and `THEN` run. When it is false, they are skipped.

```
: CHECK ( n -- )  100 > IF ." That's a big number!" THEN ;
```

`THEN` means "carry on from here", not "then do this". Reading it as "end if" helps.

Any number other than zero counts as true. That lets you test a number directly: `7 2 MOD IF ." odd" THEN` works, because the remainder is 1.

### IF, ELSE and THEN

`ELSE` gives a second path, taken when the flag is false:

```
7 2 MOD IF ." odd" ELSE ." even" THEN  odd ok
```

That line was typed at the prompt. In most Forths, `IF` only works inside a definition; ZeroForth also lets you use it directly, and runs it as soon as the `THEN` arrives. This is handy for trying things out.

Decisions can nest. This word reports the sign of a number:

```
: .SIGN ( n -- )
  DUP 0< IF ." negative" ELSE
  DUP 0= IF ." zero" ELSE ." positive" THEN THEN
  DROP ;
-5 .SIGN  negative ok
```

`IF` uses up its flag, so the word copies n with `DUP` before each test. The final `DROP` removes it.

### Leaving early: EXIT

`EXIT` leaves the current word at once. A list of tests, each ending with `EXIT`, is often clearer than deep nesting. This word names the amateur band for a frequency in kHz:

```
: .BAND ( khz -- )
  DUP 1800 2001 WITHIN IF DROP ." 160 m" EXIT THEN
  DUP 3500 4001 WITHIN IF DROP ." 80 m" EXIT THEN
  DUP 7000 7301 WITHIN IF DROP ." 40 m" EXIT THEN
  DUP 14000 14351 WITHIN IF DROP ." 20 m" EXIT THEN
  DROP ." out of band" ;
14074 .BAND  20 m ok
```

Each line drops the frequency before it leaves, so the stack is always clean. `?EXIT ( flag -- )` is a ZeroForth shorthand for `IF EXIT THEN`.

### AND, OR and NOT

`AND` is true when both flags are true, and `OR` when either is. `0=` turns true into false and false into true, so it serves as "not".

A year is a leap year if it divides by 4 but not by 100, or if it divides by 400:

```
: LEAP? ( year -- flag )
  DUP 4 MOD 0=  OVER 100 MOD 0<> AND
  SWAP 400 MOD 0= OR ;
2024 LEAP? .  -1  ok
1900 LEAP? .  0  ok
2000 LEAP? .  -1  ok
```

`AND`, `OR`, `XOR` and `INVERT` really work on the individual bits of numbers. With the flags -1 and 0 that makes no difference, but with other numbers it does: `5 3 AND .` gives 1. Chapter 8 comes back to bits.

### Choosing one of many: CASE

`CASE` compares one value with a list, and runs the branch that matches:

```
: .DAY ( n -- )
  CASE
    0 OF ." Sunday" ENDOF
    1 OF ." Monday" ENDOF
    2 OF ." Tuesday" ENDOF
    3 OF ." Wednesday" ENDOF
    4 OF ." Thursday" ENDOF
    5 OF ." Friday" ENDOF
    6 OF ." Saturday" ENDOF
    ." no such day"
  ENDCASE ;
3 .DAY  Wednesday ok
```

Each `OF` compares its number with the value. On a match, it drops the value and runs up to `ENDOF`; then the word carries on after `ENDCASE`.

The words before `ENDCASE` are the default, run when nothing matched. There the value is still on the stack, and `ENDCASE` drops it for you.

### Decisions without IF

Sometimes a calculation replaces a decision. `MIN` and `MAX` keep a number inside limits without any `IF`:

```
: CLAMP ( n lo hi -- n' )  ROT MIN MAX ;
150 0 100 CLAMP .  100  ok
-5 0 100 CLAMP .  0  ok
```

`?DUP` copies a number only if it isn't zero, which saves a `DROP` in one branch:

```
: SAFE/ ( a b -- q )  ?DUP IF / ELSE DROP 0 THEN ;
10 0 SAFE/ .  0  ok
```

### Exercises

1. Write `EVEN? ( n -- flag )`. Test it with 4, 7 and -3.
2. Write your own version of `ABS` using `IF`.
3. Write `TEEN? ( age -- flag )` using `WITHIN`.
4. Write `.GRADE ( score -- )`, which prints A for 90 or more, B for 80 or more, C for 70 or more, and F otherwise.
5. Write `.NOTE ( n -- )` with `CASE`, printing the notes C D E F G A B for 0 to 6.
6. Work out what `-1 0 AND .`, `-1 0 OR .` and `5 3 OR .` print, then check.

## Chapter 5. Loops

A loop repeats a group of words. Forth has counted loops, which run a set number of times, and conditional loops, which run until something happens.

### Counting with DO and LOOP

`DO` takes two numbers: the limit and the starting value. The words between `DO` and `LOOP` repeat, and `I` gives the current count.

```
10 0 DO I . LOOP  0 1 2 3 4 5 6 7 8 9  ok
```

The count starts at 0 and stops before the limit, so this loop runs ten times. Like `IF`, `DO` works straight at the prompt in ZeroForth.

Inside a definition, the count usually comes from the stack:

```
: STARS ( n -- )  0 ?DO [CHAR] * EMIT LOOP ;
5 STARS  ***** ok
```

`[CHAR] *` compiles the character code of `*`, which `EMIT` prints. `[CHAR]` works only inside definitions.

Note `?DO` here instead of `DO`. If the limit and start are equal, `?DO` skips the loop. Plain `DO` would run it, and `0 0 DO` would count all the way round the 64-bit numbers. Use `?DO` whenever the count might be zero.

### Loops inside loops

With one loop inside another, `I` is the count of the inner loop and `J` is the count of the outer one:

```
: TABLE ( -- )  CR 6 1 DO  6 1 DO  I J * 4 .R  LOOP CR  LOOP ;
TABLE
   1   2   3   4   5
   2   4   6   8  10
   3   6   9  12  15
   4   8  12  16  20
   5  10  15  20  25
```

`4 .R` prints a number right-aligned in four columns, so the table lines up. Chapter 8 covers number formatting.

### Other steps: +LOOP

`+LOOP` adds the number on the stack to the count, instead of 1:

```
100 0 DO I . 10 +LOOP  0 10 20 30 40 50 60 70 80 90  ok
0 10 DO I . -1 +LOOP  10 9 8 7 6 5 4 3 2 1 0  ok
```

Counting down includes the limit, 0 here, while counting up stops before it. It is a quirk of the standard: the loop ends when the count crosses the line between the limit and the number below it.

### Leaving a loop early

`LEAVE` stops a loop at once and carries on after `LOOP`:

```
10 0 DO I DUP . 5 = IF LEAVE THEN LOOP  0 1 2 3 4 5  ok
```

To leave the whole word from inside a loop, use `UNLOOP EXIT`. `UNLOOP` throws away the loop's count and limit, which `EXIT` would otherwise trip over. This test for prime numbers stops as soon as it finds a divisor:

```
: PRIME? ( n -- flag )
  DUP 2 < IF DROP FALSE EXIT THEN
  DUP 2 ?DO  DUP I MOD 0= IF DROP FALSE UNLOOP EXIT THEN  LOOP
  DROP TRUE ;
: PRIMES ( n -- )  2 ?DO I PRIME? IF I . THEN LOOP ;
30 PRIMES  2 3 5 7 11 13 17 19 23 29  ok
```

### Adding up in a loop

A loop can build up a result on the stack. Put the starting value under the loop, and let each pass add to it:

```
: SUM-TO ( n -- sum )  0 SWAP 1+ 1 ?DO I + LOOP ;
100 SUM-TO .  5050  ok
: FACT ( n -- n! )  1 SWAP 1+ 1 ?DO I * LOOP ;
20 FACT .  2432902008176640000  ok
```

`1+` adds one, so the loop includes n itself. 20! is the largest factorial that fits in 64 bits; `21 FACT .` wraps round to nonsense.

### Loops that test: BEGIN

A `BEGIN` loop repeats until a condition says stop. `BEGIN ... UNTIL` runs its body, then tests a flag, and stops when the flag is true:

```
: COUNTDOWN ( n -- )  BEGIN DUP . 1- DUP 0= UNTIL DROP ;
5 COUNTDOWN  5 4 3 2 1  ok
```

`BEGIN ... WHILE ... REPEAT` tests in the middle. While the flag is true, the words after `WHILE` run and the loop goes round again:

```
: HALVES ( n -- )  BEGIN DUP 0> WHILE DUP . 2/ REPEAT DROP ;
100 HALVES  100 50 25 12 6 3 1  ok
```

`2/` halves a number. Because the test comes first, `0 HALVES` prints nothing at all.

Here is a famous puzzle. Take a number; if it is odd, triple it and add one, and if it is even, halve it. Nobody has proved that every number reaches 1, but every number tried so far has.

```
: COLLATZ ( n -- )
  BEGIN DUP . DUP 1 > WHILE
    DUP 2 MOD IF 3 * 1+ ELSE 2/ THEN
  REPEAT DROP ;
6 COLLATZ  6 3 10 5 16 8 4 2 1  ok
```

### Loops that never end

`BEGIN ... AGAIN` loops for ever. Games and animations often use one, with a way out built in, such as a key press (Chapter 9).

When a loop runs away, press **Ctrl+C**. ZeroForth stops the program and tells you:

```
: TICK ( -- )  BEGIN ." tick " 500 MS AGAIN ;  ok
TICK tick tick tick tick
^^^^ user interrupt
```

`500 MS` waits half a second. Ctrl+C also stops waits, shell commands and network reads, so you never need to restart ZeroForth to escape a mistake.

### Exercises

1. Use `+LOOP` to print the even numbers from 2 to 20.
2. Write `STARBOX ( w h -- )`, which prints a rectangle of stars h lines high and w wide.
3. Write `STAIRS ( n -- )`, which prints one star on the first line, two on the next, and so on up to n.
4. Write `STEPS ( n -- count )`, which counts the steps `COLLATZ` takes to reach 1. How many does 27 take?
5. Write `SUMSQ ( n -- sum )`, which adds the squares from 1 to n.
6. Write `LAUNCH`, a countdown from 10 to 0 with a second between numbers, that ends with "Liftoff!".

## Chapter 6. Remembering Things

The stack holds numbers only while you work on them. To keep a number for later, such as a score or a setting, you give it a name.

### Variables

`VARIABLE` makes a named place in memory that holds one number. `!` ("store") puts a number there, and `@` ("fetch") gets it back:

```
VARIABLE SCORE  ok
10 SCORE !  ok
SCORE @ .  10  ok
5 SCORE +!  ok
SCORE ?  15  ok
```

`+!` adds to the number in a variable, and `?` prints it. `?` is just a short way to write `@ .`.

The variable's name doesn't give the number. It gives the **address** of the place where the number lives, and `@` and `!` use that address. If you type `SCORE .` you see a big number: the address itself.

| Word | Stack | Does |
| --- | --- | --- |
| `!` | ( n addr -- ) | stores n at addr |
| `@` | ( addr -- n ) | fetches the number at addr |
| `+!` | ( n addr -- ) | adds n to the number at addr |
| `?` | ( addr -- ) | prints the number at addr |
| `ON` `OFF` | ( addr -- ) | store true or false |

Variables make counters easy:

```
VARIABLE SIXES
: D6 ( -- n )  6 RANDOM 1+ ;
: ROLLS ( n -- )  0 SIXES !  0 ?DO D6 6 = IF 1 SIXES +! THEN LOOP  SIXES ? ;
600 ROLLS  95  ok
```

`6 RANDOM` gives a random number from 0 to 5, so `D6` rolls a die. Out of 600 rolls, about 100 should be sixes; run it a few times and watch the count wander.

The die is called `D6` and not `ROLL` for a reason. `ROLL` is a built-in word, and ZeroForth would warn `redefined ROLL`.

### Constants

A **constant** is a name for a number that never changes. It gives the number itself, not an address:

```
60 CONSTANT MINUTE  ok
MINUTE 5 * .  300  ok
299792458 CONSTANT LIGHT  ( metres per second )
```

Constants make programs easier to read and to change. If the screen size or a pin number appears as a constant, you change it in one place.

### Values

A **value** gives its number like a constant, but `TO` can change it:

```
3 VALUE LIVES  ok
LIVES .  3  ok
2 TO LIVES  ok
LIVES .  2  ok
-1 +TO LIVES  LIVES .  1  ok
```

`+TO` adds to a value. It is a ZeroForth extra, shared by several other Forths.

### Which one to use

Use a constant for a number that never changes. Use a value for a number you read often and change now and then, such as a setting or a count of lives.

Use a variable when a word needs the address, for example to pass it to `+!`, `ON` or a word of your own. Chapter 7 shows that a variable is the simplest case of memory you can lay out yourself.

### Local variables

When a word juggles four or five numbers, the stack words get confusing. **Local variables** give the inputs names for the length of one definition:

```
: QUAD ( x a b c -- y )  {: x a b c :}  a x * x *  b x * +  c + ;
2 1 3 5 QUAD .  15  ok
```

`{:` takes the named numbers off the stack, in stack order: c is the top. Inside the word, each name gives its number like a value. This word works out ax² + bx + c.

Names after a `|` are extra locals that start at zero. `TO` and `+TO` change a local:

```
: SUM3 ( a b c -- sum )  {: a b c | total :}  a b + TO total  total c + ;
1 2 3 SUM3 .  6  ok
```

Locals vanish when the word ends, and each run of the word gets its own. That makes them safe in words that call themselves (Chapter 14) and in tasks (Chapter 17).

Use locals when they make a word clearer, not everywhere. A word that needs many locals is often a word that should be split.

### Exercises

1. Make a variable `COUNTER`, a word `BUMP` that adds one to it, and a word `.COUNTER` that prints it.
2. Do the same with a value, `CLICKS`, and a word `CLICK`.
3. Write `SWAP-VARS ( addr1 addr2 -- )`, which exchanges the numbers in two variables.
4. Write `DIST2 ( x1 y1 x2 y2 -- d2 )` with locals. It gives the square of the distance between two points.
5. Write `SEEN ( n -- )`, which keeps the biggest number it has been given in a variable `BEST`.
6. Using `PRIME?` from Chapter 5 and a variable, count the primes up to 1000.

## Chapter 7. Memory, Arrays and Structures

Forth lets you lay out memory yourself, one cell or byte at a time. With a few words you can build arrays, tables and records of any shape.

### Cells, bytes and addresses

Memory is a long row of bytes, each with a numbered address. A **cell**, the size of one stack item, takes 8 bytes. `CELLS` turns a number of cells into a number of bytes:

```
1 CELLS .  8  ok
```

`@` and `!` move whole cells. `C@` and `C!` move single bytes, which suit characters and small numbers from 0 to 255.

### The dictionary grows

New words are stored in the dictionary, one after another. `HERE` gives the address of the next free byte, and three words add to the end:

| Word | Stack | Does |
| --- | --- | --- |
| `,` | ( n -- ) | stores a cell at `HERE` and moves past it |
| `C,` | ( c -- ) | stores a byte the same way |
| `ALLOT` | ( n -- ) | reserves n bytes |

The dictionary holds 32 MB. `UNUSED .` tells you how much is left.

### CREATE and arrays

`CREATE` makes a word that gives an address: the address of whatever comes after it in the dictionary. Follow it with `ALLOT`, and you have an array:

```
CREATE TEMPS  7 CELLS ALLOT
: TEMP ( day -- addr )  CELLS TEMPS + ;
21 0 TEMP !  23 1 TEMP !  19 2 TEMP !
1 TEMP ?  23  ok
```

`TEMPS` holds seven cells, one for each day. `TEMP` turns a day number into the address of its cell: day 1 is 8 bytes past the start, day 2 is 16 bytes past.

`ALLOT` doesn't clear the memory it reserves. `TEMPS 7 CELLS ERASE` fills the array with zeros, and `FILL ( addr u c -- )` fills it with any byte.

### Tables

With `,` you can build a table of fixed numbers as you create it:

```
CREATE DAYS-IN  31 , 28 , 31 , 30 , 31 , 30 , 31 , 31 , 30 , 31 , 30 , 31 ,
: DAYS-IN-MONTH ( month -- n )  1- CELLS DAYS-IN + @ ;
2 DAYS-IN-MONTH .  28  ok
```

The months count from 1, so `1-` turns month 1 into the first cell. A table often replaces a long `CASE`.

`DUMP` shows memory in hexadecimal, with the bytes as characters on the right:

```
DAYS-IN 32 DUMP
7EFFAAC5FCB8 1F 00 00 00 00 00 00 00 1C 00 00 00 00 00 00 00 ................
7EFFAAC5FCC8 1F 00 00 00 00 00 00 00 1E 00 00 00 00 00 00 00 ................
```

The address on the left will differ on your Cardputer. 1F is 31 in hexadecimal, and the lowest byte of each cell comes first.

### Grids

A two-dimensional grid is an array with a word to find each square. This one has 32 columns and 16 rows, one byte per square:

```
CREATE GRID  32 16 * ALLOT
: SPOT ( x y -- addr )  32 * + GRID + ;
GRID 32 16 * ERASE
1 5 10 SPOT C!
5 10 SPOT C@ .  1  ok
```

The Game of Life example, `examples/life.fs`, is built on exactly this.

### Structures

A **structure** describes a record with named fields. Each field word adds its offset to an address:

```
BEGIN-STRUCTURE BALL
  FIELD: BALL.X
  FIELD: BALL.Y
  FIELD: BALL.DX
  FIELD: BALL.DY
END-STRUCTURE
```

`BALL` is now a constant: the size of one ball, 32 bytes. Make a ball, set it up and move it:

```
CREATE B1  BALL ALLOT
100 B1 BALL.X !  50 B1 BALL.Y !  3 B1 BALL.DX !  -2 B1 BALL.DY !
: MOVE-BALL ( ball -- )
  DUP BALL.DX @ OVER BALL.X +!
  DUP BALL.DY @ SWAP BALL.Y +! ;
B1 MOVE-BALL  B1 MOVE-BALL
B1 BALL.X ?  106  ok
```

An array of structures works like an array of cells, with the structure size in place of `CELLS`:

```
CREATE BALLS  10 BALL * ALLOT
: BALL# ( i -- addr )  BALL * BALLS + ;
3 BALL# MOVE-BALL
```

`CFIELD:` makes a one-byte field, and `n +FIELD name` a field of any size.

### Memory from the system

The dictionary suits data that lives as long as your program. For memory you need only for a while, `ALLOCATE` borrows it from the system and `FREE` gives it back:

```
1000 CELLS ALLOCATE THROW  CONSTANT BIG
42 BIG 999 CELLS + !
BIG 999 CELLS + ?  42  ok
BIG FREE THROW
```

`ALLOCATE` leaves the address and an error code, which is 0 when all is well. `THROW` does nothing with a 0, and stops the program with an error otherwise. Chapter 12 explains it.

### Mistakes with memory

In many languages, a wrong address crashes the whole program. ZeroForth catches it and reports an error instead:

```
0 @
  ^ invalid memory address
```

Not every mistake is caught, though. Writing past the end of your own array quietly damages whatever comes next. Check your array sizes, and keep words like `TEMP` that compute addresses in one place.

### Exercises

1. Make an array `SQUARES` of 10 cells, fill it with the squares of 0 to 9, and print them.
2. Write `SUM-ARRAY ( addr n -- sum )`. Use it to check that the year in `DAYS-IN` has 365 days.
3. Write `MAX-ARRAY ( addr n -- max )`.
4. Make a structure `POINT` with fields `P.X` and `P.Y`, and write `.POINT ( addr -- )`, which prints a point like (3, 4).
5. Write `ONES ( n -- n )`: allocate n cells, set each to 1, add them up with `SUM-ARRAY`, and free the memory.

## Chapter 8. Text and Numbers

Forth handles text as plain bytes in memory, and it prints numbers exactly the way you ask. This chapter covers characters, strings, number formats and the colours of the text screen.

### Characters

Each character has a number, its **character code**. `CHAR` gives the code of the next character you type, and `EMIT` prints the character for a code:

```
CHAR A .  65  ok
65 EMIT  A ok
```

ZeroForth also reads a character in single quotes as its code, so `'A'` is 65 and `'a'` is 97. Inside a definition, use `[CHAR]` or the quoted form.

`TOUPPER` and `TOLOWER` change the case of a character code. `BL` is the code of a space, 32.

### Strings

A **string** in Forth is two numbers: the address of its first character, and its length. `S"` makes one and `TYPE` prints one:

```
S" Hello" TYPE  Hello ok
S" Hello" . .  5 94654350343200  ok
```

The second line shows the pair: the length 5 on top, and the address below it. Stack diagrams write a string as `c-addr u`.

With a string's address and length you can loop over its characters. `BOUNDS` turns the pair into the limits a `DO` loop wants, so `I` walks through the addresses:

```
: HAS-CHAR? ( c c-addr u -- flag )
  BOUNDS ?DO  DUP I C@ = IF DROP TRUE UNLOOP EXIT THEN  LOOP DROP FALSE ;
: VOWEL? ( c -- flag )  TOUPPER S" AEIOU" HAS-CHAR? ;
: VOWELS ( c-addr u -- n )  0 -ROT BOUNDS ?DO  I C@ VOWEL? IF 1+ THEN  LOOP ;
S" Forth in your pocket" VOWELS .  6  ok
```

### Working with strings

ZeroForth has the standard string words and a few of its own:

| Word | Stack | Does |
| --- | --- | --- |
| `COMPARE` | ( s1 u1 s2 u2 -- n ) | 0 if equal, -1 if the first sorts first, 1 if after |
| `STR=` | ( s1 u1 s2 u2 -- flag ) | true if the same, including case |
| `SEARCH` | ( s1 u1 s2 u2 -- s3 u3 flag ) | finds s2 in s1; s3 starts at the match |
| `/STRING` | ( s u n -- s+n u-n ) | drops n characters from the front |
| `-TRAILING` | ( s u -- s u2 ) | drops spaces from the end |
| `UPPER` `LOWER` | ( s u -- ) | change the case, in place |

```
S" The quick brown fox" S" brown" SEARCH . TYPE  -1 brown fox ok
S" Forth" 2 /STRING TYPE  rth ok
```

### Keeping a string

`S"` at the prompt uses a temporary buffer, which a later `S"` may reuse. To keep a string, copy it into memory of your own. A common layout stores the length in the first byte, followed by the characters:

```
CREATE CALL  16 ALLOT
: CALL! ( c-addr u -- )  15 MIN DUP CALL C!  CALL 1+ SWAP MOVE ;
: CALL@ ( -- c-addr u )  CALL COUNT ;
S" w1aw" CALL!  CALL@ 2DUP UPPER TYPE  W1AW ok
```

`MOVE` copies bytes, and `COUNT` turns the address of a length byte into a string. `15 MIN` stops a long string from running past the 16 bytes reserved.

### Numbers in other bases

`BASE` holds the number base used for reading and printing numbers. `HEX`, `DECIMAL`, `BINARY` and `OCTAL` set it, and the status bar shows it as `DEC`, `HEX`, `BIN` or `OCT`:

```
255 HEX .  FF  ok
DECIMAL  ok
```

A prefix reads one number in a given base, whatever `BASE` is: `$FF` and `0x1F` are hexadecimal, `%1010` is binary, and `#99` is decimal. `H.`, `.BIN` and `DEC.` print in hexadecimal, binary and decimal without touching `BASE`.

Binary shows the bits that `AND`, `OR`, `XOR`, `LSHIFT` and `RSHIFT` work on:

```
%1011 %0110 AND .BIN  10  ok
%1011 %0110 OR .BIN  1111  ok
1 4 LSHIFT .  16  ok
```

Bits matter when you talk to hardware (Chapter 18), where each bit of a byte often has its own meaning.

### Formatting numbers

`.R` prints a number right-aligned in a field of a given width, which lines up columns:

```
42 5 .R  -7 5 .R     42   -7 ok
```

For any other layout, Forth builds the digits one at a time, from the right. This is called **pictured numeric output**:

| Word | Does |
| --- | --- |
| `<#` | starts a number |
| `#` | adds one digit |
| `#S` | adds all the remaining digits |
| `c HOLD` | adds a character |
| `n SIGN` | adds a minus sign if n is negative |
| `#>` | finishes, leaving a string for `TYPE` |

These words work on double numbers (Chapter 11 has more on doubles). Put a `0` above a positive number to make it double. Two examples show the idea:

```
: 2DIGITS ( u -- )  0 <# # # #> TYPE ;
: .HMS ( seconds -- )  3600 /MOD 0 .R ." :" 60 /MOD 2DIGITS ." :" 2DIGITS ;
3725 .HMS  1:02:05 ok
: .FREQ ( hz -- )  0 <# # # # [CHAR] . HOLD #S #> TYPE ."  kHz" ;
14074000 .FREQ  14074.000 kHz ok
```

`2DIGITS` always prints two digits, so five seconds shows as 05. `.FREQ` adds three digits, then a point, then the rest.

### From text to numbers

`S>NUMBER?` reads a number from a string, with all the prefixes. It leaves a double number and a flag, which is false if the string isn't a number:

```
S" $FF" S>NUMBER? . D.  -1 255  ok
```

`D.` prints a double number. If you know the number fits in a cell, `DROP` removes its upper half.

### Colour and position

The text screen can show colours. `FG` sets the text colour and `BG` the background, and `NORMAL` puts them back:

```
RED FG ." Warning!" NORMAL
```

The colour names are the same ones the graphics words use: `RED`, `GREEN`, `BLUE`, `YELLOW`, `CYAN`, `ORANGE` and more (Appendix B). A colour can also be a number such as `$FF8000`.

`n ATTR!` sets bold (1), underline (2) or reverse (4), added together; `0 ATTR!` clears them. `PAGE` clears the screen, and `col row AT-XY` moves the cursor. `COLS` and `ROWS` give the size of the text screen, which depends on the text size that F2 picks.

### Exercises

1. Write `.CHARS ( c-addr u -- )`, which prints the code of each character in a string.
2. Write `COUNT-CHAR ( c c-addr u -- n )`, which counts how often a character appears.
3. Write `.HM ( minutes -- )`, which prints a number of minutes as hours and minutes, such as 2:05.
4. Write `.DOLLARS ( cents -- )`, which prints 1234 as $12.34.
5. What does `HEX 10 DECIMAL .` print, and why?
6. Print the numbers 0 to 15 in decimal, hexadecimal and binary, in three neat columns.

## Chapter 9. Reading the Keyboard

Programs come alive when they respond to keys. Forth has words that wait for a key, words that check for one without waiting, and ZeroForth adds a word that tells you which keys are held down.

### Waiting for a key

`KEY` waits for a key and leaves its character code. Type `KEY .` and press a:

```
KEY .  97  ok
```

The key you press isn't shown; `KEY` just hands over the code. This word prints codes until you press Esc, which is code 27:

```
: CODES ( -- )  BEGIN KEY DUP . K-ESC = UNTIL ;
```

`K-ESC` is a constant for 27. `K-ENTER` (13), `K-BACKSPACE` (8) and `K-TAB` (9) name the other common control keys, and `KEY-WAIT` simply waits for any key.

### Checking without waiting

`KEY?` tells you whether a key is waiting, without waiting itself. A loop can keep working until a key arrives:

```
: SPIN ( -- )  BEGIN [CHAR] . EMIT 200 MS KEY? UNTIL KEY DROP ;
```

`KEY?` doesn't take the key away, so `KEY DROP` throws it out afterwards. Otherwise the key would turn up at the prompt.

With `TICKS`, which counts milliseconds, you can time how fast someone reacts:

```
: REACTION ( -- )
  CR ." Get ready..."  2000 RANDOM 1000 + MS
  BEGIN KEY? WHILE KEY DROP REPEAT
  CR ." NOW!"  TICKS  KEY DROP  TICKS SWAP -
  CR ." You took " . ." ms" ;
```

The wait is random, between one and three seconds, so you can't guess it. The `BEGIN ... REPEAT` line throws away any key pressed too early.

### Arrows and special keys

The arrows on the CardputerZero are on the fn layer: fn+F, fn+X, fn+Z and fn+C. `KEY` ignores them, because they aren't characters. `EKEY` reads every key, and the special ones have names such as `K-UP`, `K-DOWN`, `K-LEFT`, `K-RIGHT` and `K-F1`.

This word moves an @ around the text screen with the arrows, until you press Esc:

```
VARIABLE X  VARIABLE Y
: SHOW-AT ( -- )  X @ Y @ AT-XY [CHAR] @ EMIT ;
: HIDE-AT ( -- )  X @ Y @ AT-XY SPACE ;
: CONFINE ( -- )  X @ 0 MAX COLS 1- MIN X !  Y @ 0 MAX ROWS 1- MIN Y ! ;
: WANDER ( -- )
  PAGE  10 X !  5 Y !
  BEGIN
    SHOW-AT  EKEY  HIDE-AT
    CASE
      K-UP    OF -1 Y +! ENDOF
      K-DOWN  OF  1 Y +! ENDOF
      K-LEFT  OF -1 X +! ENDOF
      K-RIGHT OF  1 X +! ENDOF
      K-ESC   OF PAGE EXIT ENDOF
    ENDCASE
    CONFINE
  AGAIN ;
```

`CONFINE` keeps the @ on the screen. When Shift, Ctrl or Alt is held, `EKEY` adds `K-SHIFT-MASK`, `K-CTRL-MASK` or `K-ALT-MASK` to the code, so Ctrl+Up is `K-UP K-CTRL-MASK OR`. Appendix A lists every key.

### Reading a line

`ACCEPT` reads a whole line, with the same editing keys as the prompt. Give it a buffer and its size, and it leaves the number of characters typed:

```
CREATE NAME  40 ALLOT
: ASK ( -- )
  CR ." What's your name? " NAME 40 ACCEPT
  CR ." Hello, " NAME SWAP TYPE ." !" ;
```

To read a number, read a line and convert it with `S>NUMBER?` from Chapter 8. `PAD` is a scratch area that is handy for this:

```
: GET-NUMBER ( -- n flag )  PAD 20 ACCEPT  PAD SWAP S>NUMBER? NIP ;
```

`NIP` removes the upper half of the double number. The flag says whether a number was typed at all.

### A guessing game

With these pieces you can write a complete game. The computer picks a number, and you guess:

```
: GUESS ( -- )
  100 RANDOM 1+ {: secret | tries :}
  CR ." I'm thinking of a number from 1 to 100."
  BEGIN
    CR ." Your guess? " GET-NUMBER
    IF  1 +TO tries
      DUP secret = IF DROP CR ." Right, in " tries . ." tries!" EXIT THEN
      secret < IF ." Too low." ELSE ." Too high." THEN
    ELSE DROP ." That's not a number." THEN
  AGAIN ;
```

A game looks like this:

```
I'm thinking of a number from 1 to 100.
Your guess? 50 Too high.
Your guess? 25 Too low.
Your guess? 40 Too low.
Your guess? 45 Too high.
Your guess? 43
Right, in 5 tries!
```

The local `secret` keeps the number for the whole game, and `tries` counts the guesses. Typing something that isn't a number doesn't count as a try.

### Keys held down

`KEY` and `EKEY` see each key press once. Games need something else: to know whether a key is being held down right now, and to see several keys at once. `KEY-DOWN?` does this:

```
'a' KEY-DOWN?  ( true while a is held down )
```

It takes a letter or digit, `BL` for the space bar, or a `K-` name such as `K-LEFT`. This word slides an @ along a line while you hold a or d, and stops when you press Esc:

```
: ESC? ( -- flag )  KEY? IF KEY K-ESC = ELSE FALSE THEN ;
VARIABLE POS
: .TRACK ( -- )  0 5 AT-XY  COLS 1- SPACES  POS @ 5 AT-XY [CHAR] @ EMIT ;
: STEER ( -- )
  PAGE  COLS 2/ POS !
  BEGIN
    'a' KEY-DOWN? IF -1 POS +! THEN
    'd' KEY-DOWN? IF  1 POS +! THEN
    POS @ 0 MAX COLS 2 - MIN POS !
    .TRACK  30 MS
  ESC? UNTIL ;
```

The @ moves smoothly for as long as you hold the key, at one step every 30 milliseconds. Hold both keys and it stays still, because both tests run on every pass.

The key presses also arrive as characters, and `ESC?` reads them, so they don't pile up. Any that remain when the program ends are thrown away before the prompt reads its next line.

### Exercises

1. Write `YES? ( -- flag )`, which waits for y or n and returns true for y. Accept capital letters too.
2. Change `WANDER` so that the @ leaves a trail of dots behind it.
3. Write `TYPING ( -- )`, which echoes keys in capitals until you press Enter.
4. Change `GUESS` so that it gives up after seven wrong guesses and shows the number.
5. Make `REACTION` print a warning instead of a time if a key was pressed before "NOW!".

## Chapter 10. Keeping Your Work

Everything you type at the prompt is lost when ZeroForth ends. Real programs live in files, and ZeroForth has an editor built in for writing them.

### Your forth folder

ZeroForth keeps your files in the folder `forth` in your home folder, written `~/forth`, and starts there. The first run puts three things in it:

| Item | What it is |
| --- | --- |
| `startup.fs` | a file that runs every time ZeroForth starts |
| `examples/` | your own copies of the example programs |
| `lib/` | a place for libraries of your own |

Forth source files end in `.fs`. `LS` lists the folder, and `CAT name` prints a file.

### The editor

`EDIT myfirst` opens the editor on `myfirst.fs`, making a new file if there isn't one. Type a few words into it:

```
\ myfirst.fs: my first program in a file
: STAR ( -- )  [CHAR] * EMIT ;
: STARS ( n -- )  0 ?DO STAR LOOP ;
: STARBOX ( w h -- )  0 ?DO CR DUP STARS LOOP DROP ;
```

The editor colours the code as you type: comments, numbers, strings and definitions each get their own colour. The line numbers on the left help you find your way.

![The ZeroForth editor with myfirst.fs open](img/editor.png)

Now press **Ctrl+R**. The editor saves the file, goes back to the prompt and loads the file, so the words are ready to use. Try `10 3 STARBOX`, then `EDIT myfirst` again to carry on.

If the file has a mistake, loading stops and the editor opens again at the bad line. The message is shown at the bottom. Fix it and press Ctrl+R again.

This cycle of edit, Ctrl+R, try, and edit again is how you will write most programs. These are the keys you need most; F1 in the editor lists them all:

| Keys | Do |
| --- | --- |
| Arrows (fn+F, fn+X, fn+Z, fn+C) | move the cursor |
| Ctrl+Left, Ctrl+Right | move by a word |
| Shift with a movement | select text |
| Ctrl+X, Ctrl+C, Ctrl+V | cut, copy and paste; with nothing selected, the whole line |
| Ctrl+K, Ctrl+D | cut the line, duplicate the line |
| Ctrl+Z, Ctrl+Y | undo, redo |
| Ctrl+F, Ctrl+N | find, find the next |
| Ctrl+G | go to a line |
| Ctrl+S | save |
| Ctrl+R or F5 | save, leave and load the file |
| Esc | leave, asking about unsaved changes |

The editor saves safely: it writes a new copy first, then swaps it for the old one. If ZeroForth closes while you have unsaved changes, they are kept in a copy with `~` on the end of its name.

### Finding your way back

`EDIT` with no name opens the file and line of the last error, or else the last file you edited. `LOCATE word` opens the editor where a word was defined, even in one of the examples.

### Loading files

`INCLUDE myfirst.fs` loads a file from the prompt or from another file. `REQUIRE` loads a file only if it hasn't been loaded already, which suits libraries.

ZeroForth looks for the file in several places: the current folder, the folder of the file being loaded, `~/forth`, `~/forth/lib`, `~/forth/examples`, and then the installed library and examples. So `INCLUDE examples/snake.fs` always works. You can leave out the `.fs`.

### Loading again

Each Ctrl+R loads your file again, defining all its words again. That's fine, but old copies of the words and variables stay behind. A marker at the top of the file clears them away first:

```
[DEFINED] --myfirst-- [IF] --myfirst-- [THEN]
MARKER --myfirst--
```

On the first load, `--myfirst--` doesn't exist yet, so `[IF]` skips it. On every later load, the old marker forgets the previous version of the program before the new one is loaded. Variables start afresh, and memory is reused.

### startup.fs

`~/forth/startup.fs` runs every time ZeroForth starts, so it is the place for anything you always want. `EDIT startup` opens it; the first run fills it with some useful settings, commented out.

To have your own words ready at every start, add a line such as `REQUIRE myfirst.fs`. If startup.fs has an error, ZeroForth reports it and carries on, so a mistake can't lock you out.

### Files from your programs

Your programs can read and write files too. A file is opened by name, which gives a **file id**, and every file word leaves an **I/O result**: 0 if all went well, or an error code. `THROW` turns an error code into an error message.

| Word | Stack | Does |
| --- | --- | --- |
| `CREATE-FILE` | ( c-addr u fam -- fid ior ) | makes a new, empty file |
| `OPEN-FILE` | ( c-addr u fam -- fid ior ) | opens a file that exists |
| `CLOSE-FILE` | ( fid -- ior ) | closes it |
| `READ-LINE` | ( c-addr u1 fid -- u2 flag ior ) | reads a line; flag is false at the end |
| `WRITE-LINE` | ( c-addr u fid -- ior ) | writes a line |
| `FILE-EXISTS?` | ( c-addr u -- flag ) | checks for a file |
| `SLURP-FILE` | ( c-addr u -- c-addr2 u2 ) | reads a whole file into memory |

The fam, or file access method, is `R/O` for reading, `W/O` for writing or `R/W` for both. This pair of words keeps a high score in a file:

```
: SAVE-HIGH ( n -- )
  S" high.txt" W/O CREATE-FILE THROW {: n fid :}
  n 0 <# #S #> fid WRITE-LINE THROW
  fid CLOSE-FILE THROW ;
: LOAD-HIGH ( -- n )
  S" high.txt" R/O OPEN-FILE IF DROP 0 EXIT THEN {: fid :}
  PAD 20 fid READ-LINE THROW DROP
  PAD SWAP S>NUMBER? NIP 0= IF DROP 0 THEN
  fid CLOSE-FILE THROW ;
1234 SAVE-HIGH  LOAD-HIGH .  1234  ok
```

`LOAD-HIGH` gives 0 if there is no file yet, which is right for a game played for the first time.

To read a whole file, loop with `READ-LINE` until its flag is false. This word prints a file with line numbers:

```
CREATE LINE-BUF  256 ALLOT
: NUMBERED ( c-addr u -- )
  R/O OPEN-FILE THROW {: fid | n :}
  BEGIN LINE-BUF 256 fid READ-LINE THROW WHILE
    1 +TO n  CR n 3 .R SPACE  LINE-BUF SWAP TYPE
  REPEAT DROP
  fid CLOSE-FILE THROW ;
S" myfirst.fs" NUMBERED
```

To add to the end of a file, open it and move to its end with `FILE-SIZE` and `REPOSITION-FILE`:

```
: LOG ( c-addr u -- )
  S" log.txt" 2DUP FILE-EXISTS? IF R/W OPEN-FILE ELSE R/W CREATE-FILE THEN THROW {: fid :}
  fid FILE-SIZE THROW fid REPOSITION-FILE THROW
  fid WRITE-LINE THROW  fid CLOSE-FILE THROW ;
S" first entry" LOG  S" second entry" LOG
CAT log.txt
```

### Folders and the shell

`LS`, `CD`, `PWD`, `MKDIR` and `CAT` work like the Linux commands of the same names. For anything else, `SH` runs the rest of the line as a shell command:

```
SH df -h
```

`SYSTEM` runs a command held in a string, and `$?` gives its exit status. Ctrl+C stops a command that runs too long. Chapter 20 shows how to read a command's output into your program with `OPEN-PIPE`.

### Blocks

Forth's oldest way to keep code is in **blocks**: numbered screens of 16 lines of 64 characters. ZeroForth keeps them in `~/forth/blocks.fb`. `1 BEDIT` edits block 1, `1 LOAD` runs it, and `1 5 THRU` runs blocks 1 to 5.

Blocks are handy for small, quick experiments, and for old Forth books that use them. For anything bigger, files are easier.

### Exercises

1. Put your favourite words from Chapters 3 to 5 in a file, and load it with `INCLUDE`.
2. Add a `REQUIRE` line for that file to `startup.fs`, and restart ZeroForth to check it.
3. Write `COUNT-LINES ( c-addr u -- n )`, which counts the lines in a file.
4. Write `COPY-FILE ( c-addr1 u1 c-addr2 u2 -- )` using `SLURP-FILE`.
5. Write a word in block 1 with the block editor, and load it with `1 LOAD`.

## Chapter 11. Floating Point

Whole numbers can't hold 2.5 or the square root of 2. For these, ZeroForth has **floating-point** numbers, which carry a fraction and can be very large or very small.

### The float stack

Floating-point numbers, or **floats**, live on a stack of their own. Type a number with a decimal point or an exponent, and it goes on the float stack:

```
1.5 2.5 F+ F.  4.  ok
2E0 FSQRT F.  1.4142135623731  ok
```

The float words have names starting with F. `F+` adds two floats, and `F.` prints one. `F.S` shows the float stack, as `.S` shows the data stack.

A number like `1e3` (1000) or `-2.5E-3` (-0.0025) has an exponent: the power of ten to multiply by. The standard insists on an exponent in every float, so you will often see `2E0` for 2. ZeroForth also accepts `1.5`, as long as `BASE` is decimal.

Be careful with a trailing point. `10.` is not a float but a double number, which comes later in this chapter.

### Float arithmetic

Most float words mirror the words you know:

| Kind | Words |
| --- | --- |
| Arithmetic | `F+` `F-` `F*` `F/` `FNEGATE` `FABS` `FMIN` `FMAX` |
| Stack | `FDUP` `FDROP` `FSWAP` `FOVER` `FROT` `FNIP` `FTUCK` |
| Powers and roots | `FSQRT` `F**` `FEXP` `FLN` `FLOG` (base 10) `FALOG` |
| Trigonometry | `FSIN` `FCOS` `FTAN` `FASIN` `FACOS` `FATAN` `FATAN2` |
| Comparison | `F<` `F>` `F=` `F0=` `F0<` (they leave flags on the data stack) |
| Memory | `FVARIABLE` `FCONSTANT` `FVALUE` `F@` `F!` `FLOATS` |

`S>F` moves a whole number from the data stack to the float stack. `F>S` moves it back, cutting off the fraction; use `FROUND` first to round instead.

```
10 S>F 3 S>F F/ F.  3.33333333333333  ok
2.7E0 F>S .  2  ok
2.7E0 FROUND F>S .  3  ok
```

### Printing floats

`F.` prints up to `PRECISION` significant digits, normally 15; `SET-PRECISION` changes that. For a fixed number of decimal places, use `F.R`:

```
PI F.  3.14159265358979  ok
PI 3 F.R  3.142 ok
PI FS.  3.14159265358979E0  ok
12345.678E0 FE.  12.345678E3  ok
```

`FS.` prints in scientific notation. `FE.` uses engineering notation, where the exponent is a multiple of 3, which fits units like kilo and mega.

### Floats aren't exact

Floats are stored in binary, and most decimal fractions have no exact binary form. Small errors creep in:

```
0.1E0 0.2E0 F+ 0.3E0 F= .  0  ok
```

The sum is 0.30000000000000004, not quite 0.3. Never test floats for exact equality. Test whether the difference is tiny instead, or use whole numbers, as Forth programmers often do.

### Angles

The trigonometry words work in radians. `DEG>RAD` and `RAD>DEG` convert, and `PI` gives π:

```
30E0 DEG>RAD FSIN F.  0.5  ok
1E0 FATAN RAD>DEG F.  45.  ok
```

A table of sines makes a good test of loops and formatting together:

```
: SINES ( -- )  91 0 DO  CR I 3 .R SPACE  I S>F DEG>RAD FSIN 4 F.R  15 +LOOP ;
SINES
  0 0.0000
 15 0.2588
 30 0.5000
 45 0.7071
 60 0.8660
 75 0.9659
 90 1.0000
```

### An antenna calculator

Floats suit radio work. A half-wave dipole is about 142.65 divided by the frequency in MHz, in metres:

```
: DIPOLE ( F: mhz -- metres )  142.65E0 FSWAP F/ ;
: M>FT ( F: metres -- feet )  3.28084E0 F* ;
14.2E0 DIPOLE 2 F.R  10.05 ok
14.2E0 DIPOLE M>FT 1 F.R  33.0 ok
```

The stack diagram `( F: mhz -- metres )` describes the float stack. A word that uses both stacks shows both, for example `F>S ( -- n ) ( F: r -- )`.

The standing wave ratio of a feed line comes from the forward and reflected power. The reflection coefficient is the square root of their ratio, and the SWR follows from it:

```
: SWR ( F: forward reflected -- swr )
  FSWAP F/ FSQRT  FDUP 1E0 F+  FSWAP 1E0 FSWAP F-  F/ ;
100E0 5E0 SWR 2 F.R  1.58 ok
```

Decibels compare two powers on a scale of tens:

```
: DB ( F: p2 p1 -- db )  F/ FLOG 10E0 F* ;
1500E0 100E0 DB 1 F.R  11.8 ok
```

So a 1500 W amplifier is only 11.8 dB louder than 100 W, about two S-units.

### Float variables

`FVARIABLE`, `FCONSTANT` and `FVALUE` work like their whole-number cousins:

```
9.80665E0 FCONSTANT G0
: FALL ( F: seconds -- metres )  FDUP F* G0 F* 2E0 F/ ;
3E0 FALL 1 F.R  44.1 ok
```

A stone falls 44 metres in three seconds. `F@` and `F!` fetch and store floats in an `FVARIABLE`, and `TO` changes an `FVALUE`.

### Double numbers

There is a second way to handle big numbers. A **double number** uses two cells, giving 128 bits, and stays exact. Type one with a trailing point:

```
123456789012. D.  123456789012  ok
9223372036854775807 2 M* D.  18446744073709551614  ok
```

`M*` multiplies two single numbers and gives a double result, so nothing overflows. `D+`, `D-`, `D.` and `D<` work on doubles, and `*/` uses a double in the middle of its sum. That's why `*/` is safe for scaling large numbers.

For money, counters or frequencies in hertz, whole numbers or doubles are usually better than floats. For measurements, physics and anything with roots or angles, floats are the right tool.

### Exercises

1. Write `C>F ( F: celsius -- fahrenheit )` with floats, and check that 37 °C is 98.6 °F.
2. Write `CIRCLE-AREA ( F: r -- area )`. It gives the area of a circle of radius r.
3. Write `QUARTER-WAVE ( F: mhz -- metres )` for a quarter-wave vertical, about 71.3 divided by the frequency.
4. Print the powers of 2 from 2⁰ to 2¹⁰ using `F**`.
5. Write `DBM>WATTS ( F: dbm -- watts )`, using `FALOG`. Check that 30 dBm is 1 watt.

## Chapter 12. Forth's Power Tools

Forth lets you handle words as data, make your own defining words, and even extend the compiler. These tools are what make Forth so flexible.

### Execution tokens

`'` (tick) looks up a word and leaves its **execution token**, or xt: a number that stands for the word. `EXECUTE` runs the word an xt stands for:

```
: SQUARE ( n -- n*n )  DUP * ;
5 ' SQUARE EXECUTE .  25  ok
```

With xts, one word can take another word as its input. `TWICE` runs any word two times:

```
: TWICE ( x xt -- x' )  {: xt :}  xt EXECUTE xt EXECUTE ;
3 ' SQUARE TWICE .  81  ok
10 ' 1+ TWICE .  12  ok
```

Inside a definition, use `[']` instead of `'`. It finds the word when the definition is compiled, not when it runs.

### Quotations

A **quotation** is a nameless piece of code that leaves its xt, written between `[:` and `;]`:

```
: SHOW-ALL ( xt -- )  5 1 DO  I OVER EXECUTE .  LOOP DROP ;
[: DUP * ;] SHOW-ALL  1 4 9 16  ok
[: DUP DUP * * ;] SHOW-ALL  1 8 27 64  ok
```

Quotations save you from naming small words you use once. ZeroForth allows them at the prompt as well as inside definitions.

### Changing a word later: DEFER

`DEFER` makes a word whose action you choose later with `IS`:

```
DEFER GREETING
: MEET ( -- )  GREETING SPACE ." Nice to meet you." ;
: HELLO ( -- )  ." Hello!" ;
' HELLO IS GREETING
MEET  Hello! Nice to meet you. ok
:NONAME ." Hi there!" ; IS GREETING
MEET  Hi there! Nice to meet you. ok
```

`MEET` was compiled once, yet its greeting changed. Deferred words let you change part of a program without reloading it, and let a word call another that is defined further down the file. `:NONAME` makes a definition without a name and leaves its xt.

### Defining words: CREATE and DOES>

`VARIABLE` and `CONSTANT` are **defining words**: words that make other words. You can write your own. `CREATE` makes the new word and lays out its data, and `DOES>` says what the new word does when it runs.

This defining word makes a test for each amateur band:

```
: BAND ( lo hi "name" -- )  CREATE , ,  DOES> ( khz -- flag )  2@ WITHIN ;
14000 14351 BAND 20M?
7000 7301 BAND 40M?
14074 20M? .  -1  ok
7030 20M? .  0  ok
```

When `BAND` runs, `CREATE` makes `20M?`, and the two commas store its limits. When `20M?` runs, the code after `DOES>` gets the address of that data; `2@` fetches both limits.

Arrays are a natural use. This defining word makes arrays that find their own cells:

```
: ARRAY ( n "name" -- )  CREATE CELLS ALLOT  DOES> ( i -- addr )  SWAP CELLS + ;
10 ARRAY READINGS
42 3 READINGS !
3 READINGS ?  42  ok
```

And a counter that counts each time you use it:

```
: TALLY ( "name" -- )  CREATE 0 ,  DOES> ( -- n )  1 OVER +! @ ;
TALLY VISITS
VISITS . VISITS . VISITS .  1 2 3  ok
```

### Words that run while compiling

Normally, the words inside a definition are compiled, to run later. An **immediate** word runs straight away, even inside a definition. `IF`, `DO` and `."` are immediate: they lay down the code that makes decisions, loops and text.

You can write such words yourself. `IMMEDIATE` marks the newest word, and `POSTPONE` compiles a word that would otherwise run at once. This adds a new control structure to Forth:

```
: UNLESS ( flag -- )  POSTPONE 0= POSTPONE IF ; IMMEDIATE
: CHECK ( n -- )  UNLESS ." it is zero" THEN ;
0 CHECK  it is zero ok
```

`UNLESS` compiles `0= IF`, so its body runs when the flag is false. In most languages only the language's designers can add control structures. In Forth, anyone can.

### Errors you can catch: CATCH and THROW

When something goes wrong, a word can **throw** an error code with `THROW`. The error travels back through every word that called it, until something catches it. If nothing does, you see the error message at the prompt.

`CATCH` runs an xt and catches any error. It leaves 0 if all went well, or the error code:

```
: SAFE/ ( a b -- q )  ['] / CATCH IF 2DROP 0 THEN ;
10 2 SAFE/ .  5  ok
10 0 SAFE/ .  0  ok
```

Dividing by zero throws -10. After a caught error, the stack has the same depth as before the `CATCH`, but the numbers in it can't be trusted, so `SAFE/` drops them.

`THROW` with 0 does nothing, which is why `ALLOCATE THROW` and `OPEN-FILE THROW` work. `ABORT"` throws with a message of your own if a flag is true:

```
: CHECK-AGE ( n -- n )  DUP 0 150 WITHIN 0= ABORT" not a valid age" ;
200 CHECK-AGE
    ^^^^^^^^^ not a valid age
```

The standard error codes are negative. For your own errors, throw positive numbers; an uncaught one shows as `error 42`. Appendix C lists the codes, and `n ERROR>TEXT TYPE` prints the text of any of them.

CATCH is also a way to tidy up. A game can catch everything, Ctrl+C included, put the screen back, and then pass the error on with `THROW`. Chapter 16 does just that.

### Exercises

1. Write `APPLY ( addr n xt -- )`, which runs an xt on each cell of an array, replacing each number with the result.
2. Use `DEFER` to make a word `SPEAK` that can be set to print "Woof" or "Meow".
3. Write a defining word `NOTE ( hz "name" -- )` whose words leave their frequency, like constants. Make `A4` from 440.
4. Write a defining word `COUNTDOWN ( n "name" -- )` whose words count down from n to 0, then stay at 0.
5. Write `TRY-DIVIDE ( a b -- )`, which prints the result, or "can't divide by zero" when b is 0. Use `CATCH`.

## Chapter 13. Graphics

The CardputerZero has a bright colour screen, and ZeroForth gives you a canvas to draw on with a few dozen words. This chapter covers shapes, colours, text and animation.

### The canvas

The **canvas** is a picture 320 pixels wide and 170 high. A point on it is given as x, counting from the left, and y, counting down from the top. So 0 0 is the top left corner, and 319 169 the bottom right; `GWIDTH` and `GHEIGHT` give the size.

The screen can show the text console, the canvas, or both. `GRAPHICS` shows the canvas alone, `TEXT` the text alone, and `4 SPLIT` the canvas with four lines of text below it. F3 at the prompt switches between the views.

You don't have to switch by hand, though. If you draw while the text is showing, ZeroForth switches to the split view for you. When a program that used `GRAPHICS` ends, the split view comes back, so you can see what you type.

### Your first picture

Type this, a line at a time:

```
CLS
RED COLOR
160 85 40 FILL-CIRCLE
YELLOW COLOR
20 20 100 50 RECT
0 0 319 169 LINE
```

`CLS` clears the canvas. `COLOR` sets the colour that the drawing words use, like choosing a pen. Each shape word takes its position and size from the stack.

| Word | Stack | Draws |
| --- | --- | --- |
| `PLOT` | ( x y -- ) | one pixel |
| `LINE` | ( x1 y1 x2 y2 -- ) | a line |
| `RECT` `FILL-RECT` | ( x y w h -- ) | a rectangle, from its top left corner |
| `ROUND-RECT` | ( x y w h r -- ) | a rectangle with rounded corners |
| `CIRCLE` `FILL-CIRCLE` | ( x y r -- ) | a circle, from its centre |
| `ELLIPSE` `FILL-ELLIPSE` | ( x y rx ry -- ) | an ellipse |
| `TRIANGLE` `FILL-TRIANGLE` | ( x1 y1 x2 y2 x3 y3 -- ) | a triangle |
| `MOVETO` `LINETO` | ( x y -- ) | lines joined end to end |
| `FLOOD` | ( x y -- ) | fills an area of one colour |

The outline shapes also have filled versions: `FILL-ROUND-RECT`, and `FILL-POLYGON` for any shape you store as a list of points.

### Colours

A colour is a number of the form `$RRGGBB`: two hexadecimal digits each for red, green and blue. `$FF8000` is orange, and named colours such as `RED`, `SKY`, `GOLD` and `NAVY` are just constants holding these numbers.

`RGB` builds a colour from three numbers from 0 to 255. `HSV` builds one from a hue in degrees around the colour wheel, with saturation and brightness from 0 to 100. Hue is the easy way to make a rainbow:

```
: RAINBOW ( -- )
  GWIDTH 0 DO  I 360 GWIDTH */ 100 100 HSV COLOR  I 0 I GHEIGHT 1- LINE  LOOP ;
```

Each of the 320 lines gets a hue from 0 to 359 degrees. `PAPER` sets the background colour that `CLS` fills with.

### Building a picture from words

A picture is a program like any other, so build it from small words. This target draws ten circles, from the largest to the smallest, in alternating colours:

```
: TARGET ( -- )
  10 0 DO
    I 2 MOD IF WHITE ELSE RED THEN COLOR
    160 85 80 I 8 * - FILL-CIRCLE
  LOOP ;
BLACK PAPER CLS TARGET
```

And a house on a sunny day:

```
: HOUSE ( -- )
  SKY PAPER CLS
  GREEN COLOR  0 140 320 30 FILL-RECT
  YELLOW COLOR  280 30 18 FILL-CIRCLE
  BROWN COLOR  100 80 120 60 FILL-RECT
  MAROON COLOR  90 80 160 35 230 80 FILL-TRIANGLE
  NAVY COLOR  145 105 30 35 FILL-RECT
  WHITE COLOR  110 90 25 20 FILL-RECT  185 90 25 20 FILL-RECT ;
```

The lawn goes first, then the sun, the walls, the roof, the door and the windows. Later shapes cover earlier ones, as when you paint.

![Pictures from this chapter: the target, the house, the sine wave and the title](img/graphics.png)

### Plotting a curve

`MOVETO` and `LINETO` join points with lines, which draws smooth curves. This word plots one cycle of a sine wave across the screen:

```
: SINE-PLOT ( -- )
  BLACK PAPER CLS  DARK-GRAY COLOR  0 85 GWIDTH HLINE
  LIME COLOR  0 85 MOVETO
  GWIDTH 0 DO
    I  I S>F GWIDTH S>F F/ 2E0 F* PI F* FSIN 70E0 F* F>S  85 SWAP -  LINETO
  LOOP ;
```

For each x, the angle runs from 0 to 2π, and the sine is scaled to 70 pixels. Because y counts downwards, the word subtracts it from the middle line, 85.

### Text on the canvas

`DRAW-TEXT ( c-addr u x y -- )` writes a string on the canvas, in the drawing colour. `GFONT` picks one of four fonts, from 0 (5×8 pixels) to 3 (12×24), and `TEXT-SCALE` makes the letters up to 16 times bigger.

`TEXT-WIDTH` measures a string, which lets you centre it:

```
: CENTRED ( c-addr u y -- )  {: a u y :}  a u  GWIDTH a u TEXT-WIDTH - 2/  y DRAW-TEXT ;
: TITLE ( -- )
  NAVY PAPER CLS  3 GFONT 2 TEXT-SCALE  YELLOW COLOR
  S" ZeroForth" 40 CENTRED
  1 TEXT-SCALE 1 GFONT  WHITE COLOR
  S" Forth in your pocket" 110 CENTRED ;
```

### Animation

An animation is a loop that draws a picture, changes something, and draws again. If the screen showed every step, you would see each frame being built, and it would flicker.

`SHOW` prevents this. After the first `SHOW`, the screen changes only when you call `SHOW` again. So draw a whole frame, then `SHOW` it:

```
VARIABLE BX  VARIABLE BY  VARIABLE DX  VARIABLE DY
8 CONSTANT R
: STEP-BALL ( -- )
  DX @ BX +!  DY @ BY +!
  BX @ R <  BX @ GWIDTH R - >  OR IF DX @ NEGATE DX ! THEN
  BY @ R <  BY @ GHEIGHT R - >  OR IF DY @ NEGATE DY ! THEN ;
: DRAW-BALL ( -- )  CLS  YELLOW COLOR  BX @ BY @ R FILL-CIRCLE  SHOW ;
: BOUNCE ( -- )
  GRAPHICS  NAVY PAPER
  160 BX !  85 BY !  3 DX !  2 DY !
  BEGIN  STEP-BALL DRAW-BALL  20 MS  KEY? UNTIL  KEY DROP ;
```

The ball moves by DX and DY on each step. When it reaches an edge, `STEP-BALL` turns its direction round. `20 MS` sets the speed: about 50 frames a second, which looks smooth. Press any key to stop.

When the prompt returns, the screen follows every change again. `AUTO-SHOW` lets you choose this yourself.

### Images and screenshots

ZeroForth can load PNG, JPEG, BMP and GIF pictures:

```
S" photo.png" LOAD-IMAGE CONSTANT PIC
PIC 0 0 DRAW-IMAGE
```

`DRAW-IMAGE-SCALED` stretches a picture to any size, and `GRAB-IMAGE` copies part of the canvas into a new image, handy for sprites. `SAVE-CANVAS` saves the canvas as a PNG file.

To keep a copy of exactly what the screen shows, press **fn+J** at any time. The picture goes into `~/forth/screenshots`, named with the date and time; `SCREENSHOT` does the same from a program. The pictures in this book were made that way.

### Exercises

1. Draw a chessboard: 8 by 8 squares of 20 pixels, in two colours.
2. Draw 50 circles of random sizes, at random places, in random colours.
3. Draw a clock face: a circle with 12 short marks around the edge. Use `FSIN` and `FCOS`.
4. Change `BOUNCE` so that the ball changes colour each time it hits a wall.
5. Make a circle that grows and shrinks smoothly, like a heartbeat, until a key is pressed.

## Chapter 14. Turtle Graphics and Recursion

Turtle graphics draws by steering a pen around the canvas. Combined with words that call themselves, it draws snowflakes, trees and other shapes that repeat at every scale.

### The turtle

Imagine a turtle holding a pen, standing in the middle of the canvas and facing up. You tell it to walk forward and to turn, and it draws as it goes:

```
CLS  4 0 DO  80 FD 90 RT  LOOP
```

That draws a square: forward 80 pixels, turn right 90 degrees, four times. `CLS` clears the canvas and sends the turtle home.

| Word | Stack | Does |
| --- | --- | --- |
| `FD` `BK` | ( n -- ) | walk forward or back n pixels |
| `RT` `LT` | ( n -- ) | turn right or left n degrees |
| `PU` `PD` | ( -- ) | lift the pen, put it down |
| `HOME` | ( -- ) | back to the middle, facing up |
| `SETXY` | ( x y -- ) | go to a point |
| `SETH` | ( n -- ) | face a direction: 0 is up, 90 right |
| `FFORWARD` `FRIGHT` `FLEFT` | ( F: r -- ) | the same with floats |

The long names `FORWARD`, `BACK`, `RIGHT`, `LEFT`, `PENUP` and `PENDOWN` also work. The turtle draws in the colour set by `COLOR`.

### Shapes from turns

A turtle that walks all the way round a shape turns through 360 degrees in total. So any regular polygon turns 360 divided by its number of sides at each corner:

```
: POLY ( sides len -- )  {: n len :}  n 0 DO  len FD  360E0 n S>F F/ FRIGHT  LOOP ;
CLS 6 50 POLY
```

The turn is a float, so a seven-sided shape closes exactly. A star turns further, 144 degrees at each point, and goes round twice:

```
: STAR ( len -- )  5 0 DO  DUP FD 144 RT  LOOP DROP ;
CLS GOLD COLOR 70 STAR
```

Repeat a shape while turning, and you get a pattern. Adding a colour from `HSV` makes a rainbow flower:

```
: FLOWER ( -- )  12 0 DO  I 30 * 100 100 HSV COLOR  4 40 POLY  30 RT  LOOP ;
```

Change the length a little at each step, and you get a spiral. Turning 91 degrees instead of 90 makes it twist:

```
: SQUARE-SPIRAL ( -- )
  CLS  100 0 DO  I 360 100 */ 100 100 HSV COLOR  I FD 91 RT  LOOP ;
```

### Words that call themselves

A word can call itself, which is called **recursion**. `RECURSE` calls the word being defined. Each call must work on a smaller problem, and there must be a smallest problem that stops the chain:

```
: FACT ( n -- n! )  DUP 2 < IF DROP 1 EXIT THEN  DUP 1- RECURSE * ;
10 FACT .  3628800  ok
```

The factorial of n is n times the factorial of n − 1. The test at the start is the **base case**: below 2, the answer is simply 1.

The Fibonacci numbers, where each is the sum of the two before, are defined the same way:

```
: FIB ( n -- fib )  DUP 2 < IF EXIT THEN  DUP 1- RECURSE  SWAP 2 - RECURSE + ;
20 FIB .  6765  ok
```

`FIB` calls itself twice for every number, so it gets slow quickly: `30 FIB` makes over two million calls. Recursion is clearest when the problem itself is made of smaller copies of itself, and pictures often are.

If a word calls itself for ever, the return stack fills up and ZeroForth stops it with `return stack overflow`. `RECURSIVE` written just after the name lets a word call itself by name, if you prefer that to `RECURSE`.

### The Koch snowflake

Take a straight line. Replace its middle third with two sides of a triangle, making four lines, each a third as long. Then do the same to each of those lines, and so on.

In Forth, the depth counts how many more times to divide:

```
: KOCH ( depth -- ) ( F: len -- )
  DUP 0= IF DROP FFORWARD EXIT THEN
  1-  3E0 F/
  FDUP DUP RECURSE  60E0 FLEFT
  FDUP DUP RECURSE  120E0 FRIGHT
  FDUP DUP RECURSE  60E0 FLEFT
  RECURSE ;
: SNOWFLAKE ( -- )
  CLS  CYAN COLOR
  PU 95 45 SETXY 90 SETH PD
  3 0 DO  130E0 4 KOCH  120 RT  LOOP ;
```

At depth 0, `KOCH` just draws the line. At any other depth, it draws four curves of the next depth down, each a third as long. The length is a float, so the small pieces still join up exactly. Three curves round a triangle make the snowflake.

### A tree

A tree is a trunk with two smaller trees growing from its top:

```
: TREE ( len -- )
  DUP 5 < IF DROP EXIT THEN
  DUP 12 < IF LIME ELSE BROWN THEN COLOR
  DUP FD
  25 LT  DUP 3 4 */ RECURSE
  50 RT  DUP 3 4 */ RECURSE
  25 LT  PU BK PD ;
: FOREST ( -- )  CLS  PU 160 165 SETXY 0 SETH PD  40 TREE ;
```

Each branch is three quarters as long as the one below it, and branches shorter than 12 pixels are drawn as leaves. The most important rule is the last line: every `TREE` leaves the turtle exactly where it found it, facing the same way. Without that, the second branch would grow from the wrong place.

### Sierpinski's triangle

This triangle is made of three half-size copies of itself, one in each corner:

```
: SIERPINSKI ( len depth -- )
  DUP 0= IF DROP  3 0 DO DUP FD 120 LT LOOP  DROP EXIT THEN
  1- SWAP 2/ SWAP {: half d :}
  half d RECURSE
  half FD  half d RECURSE  half BK
  60 LT half FD 60 RT  half d RECURSE  60 LT half BK 60 RT ;
: GASKET ( -- )  CLS  ORANGE COLOR  PU 64 160 SETXY 90 SETH PD  192 5 SIERPINSKI ;
```

Each copy is drawn from one corner, and the turtle walks to the next corner between them. Locals keep the half length and depth tidy, and each call of the word gets its own.

![The Koch snowflake, the tree, Sierpinski's triangle and the square spiral](img/turtle.png)

More drawings are in `examples/turtle.fs`. Load it, and press a key to move from one picture to the next.

### Exercises

1. Draw a row of polygons from a triangle to an octagon.
2. Draw a spiral of 36 stars, each turned 10 degrees from the last.
3. Write `SUM-DIGITS ( n -- sum )` recursively: the last digit, plus the sum of the digits of n divided by 10.
4. Change `TREE` so that it turns 30 degrees each way instead of 25. What happens with 45?
5. Draw Koch snowflakes of depth 0 to 3 side by side.

## Chapter 15. Sound, Music and Morse

The CardputerZero has a speaker, and ZeroForth turns it into a four-voice synthesiser. You can play notes, chords, tunes and sound effects, and send Morse code.

### A first sound

`BEEP` makes a short beep. `SOUND` plays a note of any pitch, given in hertz, for a number of milliseconds:

```
440 500 SOUND
```

That is the A above middle C, for half a second. `SOUND` doesn't wait for the note to finish; it puts the note in a queue and returns at once, so your program carries on while the music plays. A frequency of 0 is a rest.

| Word | Stack | Does |
| --- | --- | --- |
| `SOUND` | ( hz ms -- ) | queues a note and carries on |
| `TONE` | ( hz ms -- ) | plays a note and waits for it |
| `SOUND-WAIT` | ( -- ) | waits until all the notes have played |
| `SOUND-BUSY?` | ( -- flag ) | true while notes are still playing |
| `SILENCE` | ( -- ) | stops everything at once |

fn+S and fn+D turn the volume down and up, and fn+A mutes it. `n VOLUME` sets it from a program, from 0 to 100.

### Notes and scales

In Western music, each semitone multiplies the frequency by the twelfth root of 2, and A is 440 Hz. Musical instruments number the notes, with middle C as 60 and that A as 69. A word with floats turns a note number into hertz:

```
: MIDI>HZ ( n -- hz )  69 - S>F 12E0 F/ 2E0 FSWAP F** 440E0 F* FROUND F>S ;
60 MIDI>HZ .  262  ok
```

A major scale climbs by a fixed pattern of steps, which fits in a table:

```
CREATE MAJOR  0 , 2 , 4 , 5 , 7 , 9 , 11 , 12 ,
: SCALE ( note -- )  8 0 DO  DUP I CELLS MAJOR + @ + MIDI>HZ 250 SOUND  LOOP DROP ;
60 SCALE
```

`60 SCALE` plays C major; `62 SCALE` plays D major, with the same pattern from a different start.

### Voices and chords

ZeroForth has four **voices**, numbered 0 to 3, which play at the same time. `VOICE` chooses the voice that the next notes go to. Three voices make a chord:

```
: CHORD ( hz1 hz2 hz3 ms -- )  {: a b c ms :}
  0 VOICE a ms SOUND  1 VOICE b ms SOUND  2 VOICE c ms SOUND  0 VOICE ;
262 330 392 1000 CHORD
```

Those are C, E and G: a C major chord. Because each voice has its own queue, one voice can play a tune while another plays an accompaniment.

### Tone colours

`WAVEFORM` changes the sound of the next notes. A square wave is bright and buzzy, like an old computer, and is the default. `SINE-WAVE` is pure and smooth, `TRIANGLE-WAVE` soft like a flute, and `SAWTOOTH-WAVE` brassy. `NOISE-WAVE` hisses, which is right for drums and explosions. `LOUDNESS` sets how loud the next notes are, from 0 to 100.

Short notes in quick succession make sound effects:

```
: ZAP ( -- )  SAWTOOTH-WAVE WAVEFORM  30 0 DO  2000 I 60 * - 10 SOUND  LOOP  SQUARE-WAVE WAVEFORM ;
: BOOM ( -- )  NOISE-WAVE WAVEFORM  100 400 SOUND  SQUARE-WAVE WAVEFORM ;
: SIREN ( -- )  3 0 DO  1000 400 DO I 10 SOUND 20 +LOOP  400 1000 DO I 10 SOUND -20 +LOOP  LOOP ;
```

`ZAP` slides down from 2000 Hz in thirty steps of 10 milliseconds. Each effect puts the waveform back to square when it is done, so it doesn't surprise the next sound.

### Playing tunes

Writing music note by note in hertz is slow. `PLAY` reads music written as letters, in the **music macro language** that many old computers used:

```
S" T120 O4 L8 CDEFGAB>C4" PLAY
```

That plays a C major scale: tempo 120, octave 4, eighth notes, with the last C a quarter note an octave up.

| Write | Means |
| --- | --- |
| `C D E F G A B` | a note; add `#` or `+` for sharp, `-` for flat |
| a number after a note | its length: 1 whole, 2 half, 4 quarter, 8 eighth |
| `.` after a note | half as long again |
| `R` | a rest, with a length like a note |
| `O4`, `<`, `>` | set the octave, go down one, go up one |
| `L8` | the length of notes that don't give one |
| `T120` | the tempo, in beats a minute |
| `V0` to `V15` | the volume |
| `MS`, `MN`, `ML` | staccato, normal, legato |

This is the theme from Beethoven's Ninth Symphony, with a bass line on a second voice:

```
S" T100 L4 O4 E E F G G F E D C C D E E. L8 D L2 D" PLAY
1 VOICE  S" T100 L2 O3 C G C G C G C G" PLAY  0 VOICE
```

`PLAY` returns at once, like `SOUND`, so both voices start together. `examples/music.fs` has a longer piece with four voices and drums.

### Morse code

`MORSE` sends text as Morse code, in the background like the music:

```
S" CQ CQ DE W1AW <AR>" MORSE
```

Text between `<` and `>` is sent as one prosign, with no gap between the letters. `WPM` sets the speed in words a minute, and `CW-PITCH` the tone, from 200 to 2000 Hz.

**Farnsworth timing** sends each character fast but leaves longer gaps between them. It is a good way to learn, because you hear each letter's rhythm at full speed:

```
25 WPM 12 FARNSWORTH
```

`MORSE-CODE` gives the dots and dashes of a character as a string:

```
CHAR K MORSE-CODE TYPE  -.- ok
: .MORSE-TABLE ( -- )  [CHAR] Z 1+ [CHAR] A DO  I EMIT SPACE I MORSE-CODE TYPE 3 SPACES  LOOP ;
```

Chapter 20 builds a Morse trainer and a keyer for a real transmitter on these words.

### Sound files

`PLAY-FILE` plays a WAV, MP3 or FLAC file in the background, and `FILE-PLAYING?` tells you when it has finished:

```
S" music/song.mp3" PLAY-FILE
```

### Exercises

1. Play a C major chord, then an A minor chord (A, C, E).
2. Write `RISING ( -- )`, which plays all the notes from 48 to 84 very quickly.
3. Write a sound effect for picking up a coin: two short, high notes.
4. Write `.CODE ( c-addr u -- )`, which prints the Morse code of each letter in a string.
5. Write a tune of your own with `PLAY`, and play it at two different tempos.

## Chapter 16. Writing a Game

This chapter builds a complete game, one small piece at a time. Rocks fall from the sky; you steer a ship along the bottom and dodge them for as long as you can.

### The plan

Before writing code, split the game into parts. Each part becomes a handful of short words that you can test on their own:

1. The ship, which moves left and right while you hold a key.
2. The rocks, which fall at different speeds and start again at the top.
3. Collisions and the score.
4. A high score kept in a file.
5. The game loop, the game over screen, and a clean exit.

Type each part into one file, `dodge.fs`, in the order shown, and press Ctrl+R after each part to check it. The file starts with a marker, so that each reload starts afresh:

```
\ dodge.fs -- dodge the falling rocks
\ Hold a or d (or the arrows) to steer; Esc stops.
[DEFINED] --dodge-- [IF] --dodge-- [THEN]
MARKER --dodge--
```

### Part 1: the ship

The ship is a triangle near the bottom of the screen. Only its x position changes, so that is a variable, while its y position is a constant:

```
VARIABLE SHIP-X
GHEIGHT 16 - CONSTANT SHIP-Y
: DRAW-SHIP ( -- )
  CYAN COLOR
  SHIP-X @ 10 -  SHIP-Y 12 +   SHIP-X @  SHIP-Y   SHIP-X @ 10 +  SHIP-Y 12 +
  FILL-TRIANGLE ;
```

The three points are the bottom left corner, the tip, and the bottom right corner. To steer, the game asks on every frame whether a key is held, with `KEY-DOWN?` from Chapter 9:

```
: LEFT? ( -- flag )  'a' KEY-DOWN?  K-LEFT KEY-DOWN?  OR ;
: RIGHT? ( -- flag )  'd' KEY-DOWN?  K-RIGHT KEY-DOWN?  OR ;
: MOVE-SHIP ( -- )
  LEFT? IF -4 SHIP-X +! THEN
  RIGHT? IF 4 SHIP-X +! THEN
  SHIP-X @ 10 MAX  GWIDTH 11 - MIN  SHIP-X ! ;
```

The last line keeps the ship on the screen. You can test this part at once: `160 SHIP-X ! CLS DRAW-SHIP`.

### Part 2: the rocks

Each rock has a position and a speed, so a structure from Chapter 7 describes one, and an array holds ten:

```
BEGIN-STRUCTURE ROCK
  FIELD: ROCK.X
  FIELD: ROCK.Y
  FIELD: ROCK.SPEED
END-STRUCTURE
10 CONSTANT #ROCKS
CREATE ROCKS  #ROCKS ROCK * ALLOT
: ROCK# ( i -- addr )  ROCK * ROCKS + ;
```

A new rock starts just above the screen, at a random place, with a random speed. The speed grows with the score, so the game gets harder:

```
VARIABLE SCORE
: LEVEL ( -- n )  SCORE @ 20 / 3 MIN ;
: NEW-ROCK ( addr -- )
  GWIDTH 12 - RANDOM 6 +  OVER ROCK.X !
  -8  OVER ROCK.Y !
  3 RANDOM 1+ LEVEL +  SWAP ROCK.SPEED ! ;
: START-ROCKS ( -- )
  #ROCKS 0 DO  I ROCK# DUP NEW-ROCK  GHEIGHT RANDOM NEGATE SWAP ROCK.Y !  LOOP ;
```

`START-ROCKS` puts each rock at a different height above the screen, so they don't all arrive together. On each frame, every rock falls by its speed. A rock that leaves the bottom scores a point and starts again at the top:

```
: MOVE-ROCKS ( -- )
  #ROCKS 0 DO
    I ROCK#  DUP ROCK.SPEED @ OVER ROCK.Y +!
    DUP ROCK.Y @ GHEIGHT 8 + > IF  1 SCORE +!  NEW-ROCK  ELSE DROP THEN
  LOOP ;
: DRAW-ROCKS ( -- )
  ORANGE COLOR
  #ROCKS 0 DO  I ROCK# DUP ROCK.X @ SWAP ROCK.Y @ 6 FILL-CIRCLE  LOOP ;
```

### Part 3: collisions and the score

A rock hits the ship when it is close in both directions. `NEAR?` tests one direction, and `HIT?` checks every rock:

```
: NEAR? ( a b limit -- flag )  {: a b limit :}  a b - ABS limit < ;
: HIT? ( -- flag )
  #ROCKS 0 DO
    I ROCK#  DUP ROCK.X @ SHIP-X @ 14 NEAR?
    SWAP ROCK.Y @ SHIP-Y 6 + 10 NEAR?  AND
    IF TRUE UNLOOP EXIT THEN
  LOOP FALSE ;
: DRAW-SCORE ( -- )
  WHITE COLOR  0 GFONT
  S" SCORE " 4 4 DRAW-TEXT  SCORE @ 0 <# #S #> 40 4 DRAW-TEXT ;
```

Testing a box around the ship is simpler than testing its exact shape, and players never notice the difference.

### Part 4: the high score

The best score so far lives in a file, with the words from Chapter 10:

```
: SAVE-HIGH ( n -- )
  S" dodge.hi" W/O CREATE-FILE THROW {: n fid :}
  n 0 <# #S #> fid WRITE-LINE THROW  fid CLOSE-FILE THROW ;
: LOAD-HIGH ( -- n )
  S" dodge.hi" R/O OPEN-FILE IF DROP 0 EXIT THEN {: fid :}
  PAD 20 fid READ-LINE THROW DROP
  PAD SWAP S>NUMBER? NIP 0= IF DROP 0 THEN
  fid CLOSE-FILE THROW ;
```

### Part 5: the game

Now the pieces come together. `FRAME` draws one picture and shows it, and `SETUP` gets everything ready:

```
: ESC? ( -- flag )  KEY? IF KEY K-ESC = ELSE FALSE THEN ;
: FRAME ( -- )  CLS DRAW-ROCKS DRAW-SHIP DRAW-SCORE SHOW ;
: SETUP ( -- )
  GRAPHICS  NAVY PAPER
  GWIDTH 2/ SHIP-X !  0 SCORE !  START-ROCKS ;
```

The game over screen plays a crash, saves a new best score, and shows both scores. `RESULT` builds the line "Score 29    Best 41" with pictured numeric output, from right to left:

```
: CENTRED ( c-addr u y -- )  {: a u y :}  a u  GWIDTH a u TEXT-WIDTH - 2/  y DRAW-TEXT ;
: RESULT ( -- c-addr u )
  <#  LOAD-HIGH 0 #S 2DROP  S" Best " HOLDS  S"     " HOLDS
      SCORE @ 0 #S  S" Score " HOLDS  #> ;
: GAME-OVER ( -- )
  NOISE-WAVE WAVEFORM  80 600 SOUND  SQUARE-WAVE WAVEFORM
  SCORE @ LOAD-HIGH > IF SCORE @ SAVE-HIGH THEN
  RED COLOR  3 GFONT  S" GAME OVER" 55 CENTRED
  WHITE COLOR  1 GFONT  RESULT 95 CENTRED  SHOW
  1000 MS  BEGIN KEY? WHILE KEY DROP REPEAT  KEY DROP ;
```

The last line waits a second, throws away keys pressed during the crash, and then waits for a fresh key. Without the pause, a player still steering would skip the screen.

Finally, the game loop, and the word that starts it all:

```
: (DODGE) ( -- )
  SETUP
  BEGIN
    MOVE-SHIP MOVE-ROCKS FRAME  20 MS
    HIT? IF GAME-OVER EXIT THEN
  ESC? UNTIL ;
: DODGE ( -- )
  ['] (DODGE) CATCH  SILENCE
  DUP -28 = IF DROP 0 THEN  THROW ;
```

`DODGE` runs the game inside `CATCH`. However the game ends, by a crash, by Esc, by Ctrl+C or by a mistake in the code, the sound is stopped. Ctrl+C, error -28, is then forgotten, because stopping a game is not an error; any other error is passed on with `THROW` so you see it. Brackets around a name, as in `(DODGE)`, are a Forth habit for a word that does the inside work of another.

### Playing

Press Ctrl+R, then type `DODGE`. Hold a and d, or the left and right arrows, to steer. Every 20 points the rocks speed up, until level 3.

The finished game is also in `examples/dodge.fs`, so you can compare it with yours.

![Dodge in play, and the game over screen](img/dodge.png)

### Making it your own

The best way to learn from a game is to change it. Some ideas, from easy to harder:

- Change the colours, the number of rocks or the ship's speed.
- Make some rocks bigger, with a radius stored in the structure.
- Give the player three lives, with a short pause after each crash.
- Add a star field behind the rocks that scrolls slowly.
- Play a short note each time the score goes up.

### Exercises

1. Add a field `ROCK.COLOR` and give each rock a random colour from `HSV`.
2. Show the level next to the score.
3. Add a pause key: p stops the game until p is pressed again.
4. Make the ship flash for a second when the game starts.

## Chapter 17. Doing Several Things at Once

ZeroForth can run several programs at the same time, called **tasks**. A clock can tick in a corner while you type at the prompt, or a long calculation can run in the background.

### A first task

`TASK` makes a task with a name. `ACTIVATE`, inside a definition, hands the rest of that definition to the task and returns at once:

```
VARIABLE COUNTER
TASK COUNTING
: COUNT-UP ( -- )  COUNTING ACTIVATE  BEGIN 1 COUNTER +! 100 MS AGAIN ;
COUNT-UP  ok
```

The prompt comes straight back, but the task keeps going. Type `COUNTER ?` a few times, and watch the number climb by ten every second.

### Taking turns

ZeroForth's tasks take turns: each task runs until it waits, and then the next task gets its go. This is called **cooperative multitasking**. These words wait, and so let the other tasks run:

| Word | Waits for |
| --- | --- |
| `PAUSE` | nothing; it just lets the others have a turn |
| `MS` | a time to pass |
| `KEY`, `EKEY`, `ACCEPT` | a key or a line |
| `SOUND-WAIT` | the music to finish |
| `STOP` | another task to `WAKE` it |

The prompt waits for your typing in the same way, so tasks run while you work. A task that loops without ever waiting would hold everything up, so a long calculation in a task should call `PAUSE` now and then. That costs almost nothing: a task waiting for time or a key steps aside, and the busy task gets the whole processor.

### Watching and controlling tasks

`.TASKS` lists the tasks and what they are doing:

```
.TASKS
main         running (current)
COUNTING     sleeping
```

`main` is the prompt itself. `COUNTING` shows as sleeping because it spends nearly all its time in `MS`.

| Word | Stack | Does |
| --- | --- | --- |
| `SLEEP` | ( task -- ) | stops a task until `WAKE` |
| `WAKE` | ( task -- ) | lets it run again |
| `KILL` | ( task -- ) | ends it; `ACTIVATE` can start it again |
| `STOP` | ( -- ) | puts the running task to sleep |

`COUNTING SLEEP` freezes the counter, `COUNTING WAKE` sets it going, and `COUNTING KILL` ends it.

### A clock in the background

This clock shows the time in large figures on the canvas, while the prompt carries on below it:

```
: HH:MM:SS ( -- c-addr u )
  TIME&DATE 2DROP DROP
  <#  ROT 0 # # 2DROP  [CHAR] : HOLD  SWAP 0 # # 2DROP  [CHAR] : HOLD  0 # #  #> ;
: CENTRED ( c-addr u y -- )  {: a u y :}  a u  GWIDTH a u TEXT-WIDTH - 2/  y DRAW-TEXT ;
: DRAW-CLOCK ( -- )
  BLACK COLOR  0 0 GWIDTH 100 FILL-RECT
  3 GFONT 3 TEXT-SCALE  GOLD COLOR  HH:MM:SS 14 CENTRED
  1 TEXT-SCALE ;
TASK TICKER
: CLOCK-ON ( -- )  BLACK PAPER CLS 4 SPLIT  TICKER ACTIVATE  BEGIN DRAW-CLOCK 1000 MS AGAIN ;
: CLOCK-OFF ( -- )  TICKER KILL ;
```

`TIME&DATE` gives the seconds, minutes, hours, day, month and year; `HH:MM:SS` keeps the first three and builds them into a string. After `CLOCK-ON`, try some sums at the prompt while the seconds tick by. `examples/clock.fs` is a fancier analogue version.

![The clock ticking on the canvas while the prompt stays free below it](img/clock.png)

### Work in the background

A task can also do a long job while you carry on. This one counts the primes up to a limit, using `PRIME?` from Chapter 5:

```
VARIABLE LIMIT  VARIABLE FOUND  VARIABLE DONE
TASK WORKER
: COUNT-PRIMES ( n -- )
  LIMIT !  0 FOUND !  DONE OFF
  WORKER ACTIVATE
  LIMIT @ 1+ 2 ?DO  I PRIME? IF 1 FOUND +! THEN  PAUSE  LOOP
  DONE ON ;
20000 COUNT-PRIMES  ok
```

The prompt returns at once. When `DONE ?` shows -1, `FOUND ?` gives the answer, 2262.

Notice how the limit reaches the task: through a variable. A new task starts with empty stacks, so a number left on the stack before `ACTIVATE` stays behind. If `COUNT-PRIMES` tried to use it, the task would stop with an error.

### What tasks share

Tasks share the dictionary, so they share every variable, the canvas and the screen. Each task has its own stacks, its own `BASE` and `PAD`, and its own buffer for pictured numbers, so `HEX` in one task doesn't change the prompt. `USER` makes a variable with a separate copy in every task.

The drawing colour and font are shared too. That is why `DRAW-CLOCK` sets its colour and font every time it draws, and why you should set `COLOR` before drawing at the prompt while the clock runs.

If a task makes a mistake, it ends with a message such as `task WORKER: division by zero`, and everything else carries on.

### Exercises

1. Make a task that beeps every five seconds, with words to start and stop it.
2. Add the date to the clock, in a smaller font under the time.
3. Write a task that blinks a red dot in the corner of the canvas twice a second.
4. Run two counting tasks at different speeds. After ten seconds, compare their counts.
5. Count the primes up to 100000 in the background, and have the task print a message when it has finished.

## Chapter 18. Talking to Hardware

Forth was born to control machines, and the CardputerZero has plenty to control. This chapter covers the GPIO pins, the I2C and SPI buses, serial ports, infrared, and the built-in power and motion sensors.

### Before you start

The hardware words go through the Linux drivers, which guard each device. If a word fails with `permission denied`, your user needs to join the group that owns the device: usually `gpio`, `i2c`, `spi` or `dialout`. Add yourself with `SH sudo adduser $USER gpio`, then log in again.

If the hardware isn't there at all, you get an error such as `No such file or directory` or `no such device or hardware not available`. Nothing breaks; check the wiring and the device name.

The CardputerZero's pins work at 3.3 volts. Never connect them to 5 volts, and always put a resistor in series with an LED.

### GPIO: pins you switch

**GPIO** pins (general-purpose input and output) are the simplest way to talk to the outside world. An output pin can switch an LED on and off; an input pin can read a button. Pins are numbered by their GPIO line, the same numbers the Raspberry Pi uses.

| Word | Stack | Does |
| --- | --- | --- |
| `OUTPUT` | ( pin -- ) | makes a pin an output |
| `HIGH` `LOW` | ( pin -- ) | sets an output on or off |
| `TOGGLE` | ( pin -- ) | flips an output |
| `PIN!` | ( flag pin -- ) | sets an output from a flag |
| `INPUT` `INPUT-PULLUP` | ( pin -- ) | makes a pin an input, with or without a pull-up resistor |
| `PIN@` | ( pin -- flag ) | true if the pin is high |
| `RELEASE-PIN` | ( pin -- ) | hands the pin back |

Wire an LED and a 330 Ω resistor from GPIO 5 to ground, and this blinks it ten times:

```
: BLINK ( -- )  5 OUTPUT  20 0 DO  5 TOGGLE 250 MS  LOOP ;
```

A button from a pin to ground reads as high until it is pressed, thanks to the pull-up resistor inside the chip:

```
: PRESSED? ( pin -- flag )  PIN@ 0= ;
: WAIT-PRESS ( pin -- )  DUP INPUT-PULLUP  BEGIN DUP PRESSED? UNTIL DROP ;
```

A blink makes a natural background task, as in Chapter 17. `examples/blink.fs` keeps an LED blinking while you work, and counts button presses.

### I2C: sensors on two wires

**I2C** connects many small chips, such as sensors, displays and clocks, to the same two wires. Each chip has an address from $08 to $77. The Grove port on the CardputerZero can carry I2C; switch it over and turn on its 5 V supply first:

```
GROVE-I2C  TRUE GROVE-POWER
I2C-SCAN
```

`I2C-SCAN` prints a table of every address that answers, which is the first thing to do with any new sensor.

| Word | Stack | Does |
| --- | --- | --- |
| `I2C-PROBE` | ( addr -- flag ) | true if a device answers |
| `I2C-REG@` | ( reg addr -- byte ) | reads one register |
| `I2C-REG!` | ( byte reg addr -- ) | writes one register |
| `I2C-WRITE` | ( c-addr u addr -- ior ) | sends bytes |
| `I2C-READ` | ( c-addr u addr -- ior ) | receives bytes |
| `I2C-BUS` | ( n -- ) | chooses the bus; the Grove port is bus 1 |

An SHT30 temperature and humidity sensor, as in the M5Stack ENV unit, lives at $44. You send it a two-byte command, wait, and read six bytes:

```
CREATE SHT-DATA  6 ALLOT
: SHT-MEASURE ( -- )
  $24 SHT-DATA C!  $00 SHT-DATA 1+ C!
  SHT-DATA 2 $44 I2C-WRITE THROW
  20 MS
  SHT-DATA 6 $44 I2C-READ THROW ;
: BE16 ( addr -- u )  DUP C@ 8 LSHIFT SWAP 1+ C@ OR ;
: CELSIUS ( F: -- r )  SHT-DATA BE16 S>F 175E0 F* 65535E0 F/ 45E0 F- ;
SHT-MEASURE CELSIUS 1 F.R
```

The sensor sends each reading as two bytes, the high byte first, which `BE16` puts together. The formula in `CELSIUS` comes from the sensor's data sheet. Every I2C chip has a data sheet like this, and reading it is most of the work. `examples/i2c.fs` is the complete program, with humidity too.

### SPI: fast serial chips

**SPI** is a faster bus, used by displays, memory chips and radio modules. `SPI-OPEN` opens a bus and chip select, `SPI-MODE` and `SPI-SPEED` set it up, and `SPI-XFER` sends bytes while receiving the same number back:

```
0 0 SPI-OPEN THROW
0 SPI-MODE  1000000 SPI-SPEED
PAD 4 SPI-XFER THROW
```

The bytes sent from `PAD` are replaced by the bytes received.

### Serial ports

A serial port, such as a USB adapter on `/dev/ttyUSB0`, opens like a file. `SERIAL-OPEN` sets it to the speed you give, with 8 data bits, no parity and one stop bit:

```
S" /dev/ttyUSB0" 9600 SERIAL-OPEN THROW VALUE PORT
S" Hello" PORT WRITE-FILE THROW
PAD 40 PORT READ-FILE THROW  PAD SWAP TYPE
```

`READ-FILE` waits up to half a second for data to arrive. `FILE-READY?` tells you whether anything is waiting, without waiting itself.

Serial ports also have control lines. `SERIAL-DTR` and `SERIAL-RTS` switch them on and off, which is handy for keying a radio transmitter; Chapter 20 uses this for a Morse keyer.

### Infrared

The CardputerZero can send infrared remote-control codes. Most TV remotes use the NEC code, which is an address and a command:

```
$04 $08 IR-NEC THROW
```

`IR-RECEIVE` gives a received code and true, or just false, when an infrared receiver is fitted. `examples/ir-remote.fs` shows the codes of any remote you point at it, so you can copy them.

### Power and sensors

The CardputerZero knows about its own battery, temperature and movement:

| Word | Stack | Gives |
| --- | --- | --- |
| `BATTERY` | ( -- n ) | the charge in percent, or -1 if unknown |
| `BATTERY-MV` | ( -- n ) | the battery voltage in millivolts |
| `CHARGING?` | ( -- flag ) | true while charging |
| `CPU-TEMP` | ( -- n ) | the processor temperature, in thousandths of a degree |
| `BACKLIGHT` | ( n -- ) | sets the screen brightness, in percent |
| `IMU?` | ( -- flag ) | true if there is a motion sensor |
| `ACCEL` | ( F: -- x y z ) | acceleration in m/s² on three axes |
| `GYRO` | ( F: -- x y z ) | rotation in radians a second |

Lying flat, the accelerometer reads about 9.8 on the z axis: gravity. Tilt the Cardputer, and some of that moves to x or y. The angle comes from `FATAN2`:

```
: X-TILT ( F: -- degrees )  ACCEL FNIP FATAN2 RAD>DEG ;
: TILT-METER ( -- )  BEGIN  CR X-TILT 1 F.R ." degrees"  200 MS  KEY? UNTIL KEY DROP ;
```

`FNIP` drops y, leaving x and z for `FATAN2`. `examples/level.fs` turns the same idea into a spirit level with a moving bubble, and `examples/sysinfo.fs` shows the battery, temperature and network on one screen.

### Exercises

1. Write `SOS-LIGHT ( pin -- )`, which flashes SOS on an LED: three short, three long, three short.
2. Write a word that prints the battery level every minute, as a background task.
3. Write `.CPU-TEMP ( -- )`, which prints the temperature with one decimal place, such as 47.3 C.
4. Using `I2C-SCAN`, find what is on your Grove port. Look up the address in the sensor's data sheet.
5. Write a word that beeps when the Cardputer is tilted more than 30 degrees.

## Chapter 19. Networking

The CardputerZero has Wi-Fi, and ZeroForth can talk over it. A network connection is just another file, so the file words from Chapter 10 read and write it.

### Where am I?

`HOSTNAME` and `IP-ADDRESS` give the name and address of your Cardputer on the network:

```
HOSTNAME TYPE  cardputer ok
IP-ADDRESS TYPE  192.168.1.42 ok
```

`IP-ADDRESS` gives an empty string when there is no network. Yours will show your own name and address; you will need the address later in this chapter.

### A TCP client

Most of the Internet runs on **TCP**, which carries a stream of bytes between two programs. `TCP-CONNECT` connects to a host and port, and gives a file id:

```
CREATE LINE-BUF  256 ALLOT
: FETCH ( -- )
  S" example.com" 80 TCP-CONNECT THROW {: web :}
  S\" GET / HTTP/1.0\r\nHost: example.com\r\n\r\n" web WRITE-FILE THROW
  BEGIN  LINE-BUF 256 web READ-LINE THROW  WHILE  CR LINE-BUF SWAP TYPE  REPEAT DROP
  web CLOSE-FILE THROW ;
```

This speaks the web's language, HTTP. The request asks for the page `/`, names the site, and ends with a blank line. `S\"` is like `S"` but understands escapes: `\r\n` is the carriage return and line feed that ends each line of the request.

The server answers with a few lines of headers, a blank line, and then the page. `FETCH` prints all of it, and stops when the server closes the connection. `TCP-CONNECT` gives up after ten seconds if nobody answers.

### Secure sites

Most sites today use HTTPS, which encrypts everything, and ZeroForth doesn't speak it. The `curl` program does, and `OPEN-PIPE` lets you read its output like a file:

```
: SHELL-LINE ( c-addr u -- )
  R/O OPEN-PIPE THROW {: pipe :}
  LINE-BUF 256 pipe READ-LINE THROW DROP  LINE-BUF SWAP TYPE
  pipe CLOSE-PIPE THROW DROP ;
S" curl -s https://wttr.in/?format=3" SHELL-LINE
```

That prints a one-line weather report. `CLOSE-PIPE` leaves the command's exit status, which this word drops. The same trick reads the output of any Linux command.

### A tiny web server

Turned round, the same words make a server. `TCP-LISTEN` waits for connections on a port, and `TCP-ACCEPT` gives a file id for each visitor. This server answers every request with a status report:

```
: -CR ( c-addr u -- c-addr u2 )  DUP IF 2DUP + 1- C@ 13 = IF 1- THEN THEN ;
CREATE REQUEST  256 ALLOT  VARIABLE REQUEST-LEN
: READ-REQUEST ( fid -- )  {: fid :}
  REQUEST 256 fid READ-LINE THROW DROP  REQUEST SWAP -CR NIP REQUEST-LEN !
  BEGIN  LINE-BUF 256 fid READ-LINE THROW  SWAP LINE-BUF SWAP -CR NIP 0<> AND  WHILE REPEAT ;
: ASKED? ( c-addr u -- flag )  REQUEST REQUEST-LEN @ 2SWAP SEARCH NIP NIP ;
```

`READ-REQUEST` keeps the first line, such as `GET /beep HTTP/1.1`, and skips the headers up to the blank line. `-CR` trims the carriage return from the end of each line. `ASKED?` looks for a word in the first line.

The reply is a line of headers, then the report. `OUTFILE-EXECUTE` runs a word with its output going to a file instead of the screen, so `."` and `.` write straight to the visitor:

```
VARIABLE VISITS
: .STATUS ( -- )
  ." ZeroForth on " HOSTNAME TYPE CR
  ." Battery: " BATTERY . ." %" CR
  ." Visits: " VISITS ? CR ;
: REPLY ( fid -- )  {: fid :}
  S\" HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\n" fid WRITE-FILE THROW
  ['] .STATUS fid OUTFILE-EXECUTE ;
: SERVE-ONE ( server -- )
  TCP-ACCEPT THROW {: client :}
  client READ-REQUEST  1 VISITS +!
  S" /beep" ASKED? IF BEEP THEN
  client REPLY  client CLOSE-FILE THROW ;
```

The server runs as a task, so the prompt stays free. `TCP-ACCEPT` lets other tasks run while it waits for a visitor:

```
TASK WEB-TASK
VARIABLE SERVER
: WEB-ON ( -- )
  8080 TCP-LISTEN THROW SERVER !
  WEB-TASK ACTIVATE  BEGIN SERVER @ SERVE-ONE AGAIN ;
: WEB-OFF ( -- )  WEB-TASK KILL  SERVER @ CLOSE-FILE THROW ;
```

After `WEB-ON`, open a browser on a phone or computer on the same Wi-Fi, and go to `http://` followed by your Cardputer's address and `:8080`. The report appears. Add `/beep` to the address, and the Cardputer beeps.

This server is simple on purpose. It handles one visitor at a time, and a visitor who connects but never sends anything holds it up. For a home network that is fine.

### UDP: short messages

**UDP** sends single messages, called datagrams, with no connection. Nothing guarantees that they arrive, but they are quick and simple, and one message can go to every machine on the network at once.

```
CREATE MSG  64 ALLOT
4210 UDP-OPEN THROW VALUE SOCK
S" hello by UDP" S" 127.0.0.1" 4210 SOCK UDP-SEND THROW
MSG 64 SOCK UDP-RECV THROW  MSG SWAP TYPE  hello by UDP ok
```

`UDP-OPEN` opens a port, here 4210. `UDP-SEND` sends a string to a host and port; 127.0.0.1 always means this machine, so the message comes straight back. `UDP-RECV` never waits: it gives 0 if no message has arrived.

To send to every machine on your network, use its broadcast address, usually your address with 255 at the end, such as 192.168.1.255. Two Cardputers running this loop can chat:

```
: LISTEN ( -- )
  BEGIN
    MSG 64 SOCK UDP-RECV THROW ?DUP IF CR MSG SWAP TYPE THEN
    50 MS
  KEY? UNTIL KEY DROP ;
```

### Exercises

1. Make the web server send HTML: a heading with the host name, and the battery level in bold. Use `text/html` as the content type.
2. Add a page `/time` that shows the time, using `HH:MM:SS` from Chapter 17.
3. Write `SAY ( "text" -- )`, which broadcasts the rest of the line by UDP, so two Cardputers can chat with `SAY` and `LISTEN`.
4. Use `SHELL-LINE` to show the Cardputer's uptime, with the command `uptime -p`.
5. Make `LISTEN` beep when a message arrives.

## Chapter 20. Projects for Radio Amateurs

The CardputerZero fits in a shirt pocket and runs for hours on its battery, which makes it a fine companion in the shack and in the field. This chapter collects projects for radio amateurs, using the words from earlier chapters and three libraries that come with ZeroForth.

### Grid locators

Radio amateurs give their position as a **Maidenhead locator** such as FN31pr: a rectangle of the Earth's surface named by letters and digits. The `maidenhead.fs` library converts positions to locators and back, and works out distances and headings:

```
REQUIRE maidenhead.fs
41.7148E0 -72.7273E0 LATLON>GRID TYPE  FN31pr ok
S" FN31pr" S" IO91wm" .PATH
FN31pr to IO91wm: 5415 km (3365 mi), heading 52 deg, back 289 deg
```

Latitude is positive to the north and longitude positive to the east. Locators of 2, 4, 6 or 8 characters work, in either case.

| Word | Stack | Gives |
| --- | --- | --- |
| `LATLON>GRID` | ( F: lat lon -- ) ( -- c-addr u ) | the 6-character locator |
| `GRID>LATLON` | ( c-addr u -- ) ( F: -- lat lon ) | the centre of a locator's square |
| `GRID-DISTANCE` | ( c-addr1 u1 c-addr2 u2 -- ) ( F: -- km ) | the great-circle distance |
| `GRID-BEARING` | ( c-addr1 u1 c-addr2 u2 -- ) ( F: -- degrees ) | the heading from the first to the second |
| `.PATH` | ( c-addr1 u1 c-addr2 u2 -- ) | all of it, in words |

With your own locator in a word, a beam heading is one word away. `PARSE-NAME` takes the next word you type after it as a string:

```
: MY-GRID ( -- c-addr u )  S" FN31pr" ;
: BEAM ( "grid" -- )  MY-GRID PARSE-NAME GRID-BEARING CR 0 F.R ." degrees" ;
BEAM PM95vq
334 degrees ok
```

Put your own locator in `MY-GRID`. `examples/grid.fs` adds a compass rose that points the way.

### Morse practice

The Morse words from Chapter 15 make a simple copying drill. The Cardputer sends a random letter, and you type what you heard:

```
CREATE ONE  1 ALLOT
: SEND-CHAR ( c -- )  ONE C!  ONE 1 MORSE  SOUND-WAIT ;
: QUIZ ( n -- )  {: n | right :}
  CR
  n 0 ?DO
    26 RANDOM [CHAR] A +
    DUP SEND-CHAR
    KEY TOUPPER OVER = IF  1 +TO right  EMIT
    ELSE  [CHAR] ( EMIT EMIT [CHAR] ) EMIT  THEN
  LOOP
  CR right . ." right out of " n . ;
20 QUIZ
```

A correct answer shows the letter; a wrong one shows the right letter in brackets. Set the speed with `WPM` and the spacing with `FARNSWORTH` before you start.

`examples/morse-trainer.fs` is a fuller trainer using the Koch method: it starts with two letters at full speed and adds a new one each time you reach 90 percent. Load it and type `TRAIN`.

### A Morse keyer

A USB serial adapter can key a real transmitter. Its DTR line switches on and off under program control, and a small circuit turns that into a key closure.

Never connect the serial adapter straight to your radio's key jack. Use an optocoupler such as a 4N25, or a transistor such as a 2N2222 with a resistor in its base, so the radio sees only a switch. Check your radio's manual for the keying voltage and polarity.

The program times each dot and dash itself. At w words a minute, a dot lasts 1200/w milliseconds; a dash is three dots, and the gaps are one dot inside a letter, three between letters and seven between words:

```
0 VALUE KEYPORT
: TX-ON ( -- )   TRUE KEYPORT SERIAL-DTR ;
: TX-OFF ( -- )  FALSE KEYPORT SERIAL-DTR ;
: DOT-MS ( -- ms )  1200 WPM@ / ;
: ELEMENT ( n -- )  DOT-MS *  TX-ON  700 OVER SOUND  MS  TX-OFF  DOT-MS MS ;
: SEND-CODE ( c-addr u -- )
  BOUNDS ?DO  I C@ [CHAR] . = IF 1 ELSE 3 THEN ELEMENT  LOOP
  DOT-MS 2* MS ;
: KEY-TEXT ( c-addr u -- )
  BOUNDS ?DO
    I C@ BL = IF  DOT-MS 4 * MS  ELSE  I C@ MORSE-CODE SEND-CODE  THEN
  LOOP ;
```

`ELEMENT` keys for n dots and plays a 700 Hz sidetone through the speaker at the same time. `SEND-CODE` sends the dots and dashes of one letter, and `KEY-TEXT` a whole message, with `MORSE-CODE` from Chapter 15 doing the lookup. The gaps add up: one dot after each element, two more after each letter, and four more for a space.

Open the port and send a call:

```
S" /dev/ttyUSB0" 9600 SERIAL-OPEN THROW TO KEYPORT
20 WPM  S" CQ CQ DE W1AW K" KEY-TEXT
```

The speed of the port doesn't matter, since no data is sent. Try it first with the radio on a dummy load.

### Rig control with rigctld

**Hamlib** is a free library that speaks the control language of hundreds of radios. Its server, `rigctld`, accepts simple commands over the network, and `rigctl.fs` speaks to it. Start `rigctld` for your radio, on the Cardputer or on another computer:

```
SH rigctld -m 3073 -r /dev/ttyUSB0 -s 19200 &
```

That is for an IC-7300; `rigctl -l` lists the model numbers, and `-m 1` is a pretend radio for testing. Then:

```
REQUIRE rigctl.fs
S" localhost" 4532 RIG-OPEN
RIG-FREQ@ .MHZ  14.074.000  ok
7030000 RIG-FREQ!
S" CW" 500 RIG-MODE!
```

| Word | Stack | Does |
| --- | --- | --- |
| `RIG-OPEN` | ( c-addr u port -- ) | connects to `rigctld` |
| `RIG-FREQ@` `RIG-FREQ!` | ( -- hz ) ( hz -- ) | reads or sets the frequency |
| `RIG-MODE@` | ( -- c-addr u ) | the mode, such as USB or CW |
| `RIG-MODE!` | ( c-addr u passband -- ) | sets the mode and filter width |
| `RIG-PTT!` | ( flag -- ) | transmits or receives |
| `RIG-STRENGTH@` | ( -- db ) | the signal in dB above S9, where S0 is -54 |
| `.MHZ` | ( hz -- ) | prints a frequency as 14.074.000 |

A table of frequencies makes a channel hopper, here for the QRP calling frequencies:

```
CREATE CHANNELS  7030000 , 10116000 , 14060000 , 18086000 , 21060000 ,
: HOP ( -- )  5 0 DO  I CELLS CHANNELS + @ DUP RIG-FREQ! CR .MHZ  1000 MS  LOOP ;
```

And the graphics words turn the signal strength into an S-meter:

```
: METER-BAR ( db -- )
  BLACK PAPER CLS  WHITE COLOR  S" S-meter" 10 40 DRAW-TEXT
  DUP 54 + 3 * 0 MAX 300 MIN
  SWAP 0> IF RED ELSE LIME THEN COLOR
  10 60 ROT 30 FILL-RECT ;
: S-METER ( -- )  GRAPHICS  BEGIN RIG-STRENGTH@ METER-BAR SHOW 200 MS  KEY? UNTIL KEY DROP ;
```

The bar grows by 3 pixels a dB, from S0 at the left, and turns red above S9. `examples/rig.fs` is a large frequency display with a tuning knob on the arrow keys.

### Icom radios with CI-V

Icom radios also have their own control protocol, **CI-V**, on a serial port or USB. `civ.fs` speaks it directly, with no `rigctld` in between:

```
REQUIRE civ.fs
$94 TO CIV-RADIO
S" /dev/ttyUSB0" 19200 CIV-OPEN
CIV-FREQ@ .MHZ
7030000 CIV-FREQ!
```

`CIV-RADIO` is the radio's CI-V address, set in its menus: $94 for an IC-7300, $A4 for an IC-705, $A2 for an IC-9700 and $4C for an IC-821. The speed must match the radio's setting, or the radio must be set to Auto. `CIV-MODE@` and `CIV-MODE!` read and set the mode, and `.CIV-MODE` prints a mode's name.

### A logbook

A log records each contact: the date and time in UTC, the call, the band, the mode and the signal report. A CSV file, one contact a line with commas between the fields, opens in any spreadsheet.

The time comes from the Linux `date` command through a pipe, as in Chapter 19:

```
CREATE OUT-BUF  80 ALLOT
: COMMAND-LINE ( c-addr u -- c-addr2 u2 )
  R/O OPEN-PIPE THROW {: pipe :}
  OUT-BUF 80 pipe READ-LINE THROW DROP  OUT-BUF SWAP
  pipe CLOSE-PIPE THROW DROP ;
S" date -u +%Y-%m-%d,%H%M" COMMAND-LINE TYPE  2026-12-09,0310 ok
```

`LOGFILE` opens the log and moves to its end, and `QSO` reads four words from the line you type and writes them out:

```
: LOGFILE ( -- fid )
  S" log.csv" 2DUP FILE-EXISTS? IF R/W OPEN-FILE ELSE R/W CREATE-FILE THEN THROW
  DUP FILE-SIZE THROW 2 PICK REPOSITION-FILE THROW ;
: FIELD, ( c-addr u fid -- )  {: fid :}  fid WRITE-FILE THROW  S" ," fid WRITE-FILE THROW ;
: QSO ( "call" "band" "mode" "report" -- )
  LOGFILE {: fid :}
  S" date -u +%Y-%m-%d,%H%M" COMMAND-LINE fid FIELD,
  PARSE-NAME 2DUP UPPER fid FIELD,
  PARSE-NAME fid FIELD,
  PARSE-NAME 2DUP UPPER fid FIELD,
  PARSE-NAME fid WRITE-LINE THROW
  fid CLOSE-FILE THROW ;
```

Logging a contact takes one line, and `CAT` shows the log:

```
QSO w1aw 20m cw 599
QSO k1abc 40m ssb 59
CAT log.csv
2026-12-09,0310,W1AW,20m,CW,599
2026-12-09,0310,K1ABC,40m,SSB,59
```

The call and mode are changed to capitals, so the log stays tidy however you type.

### Exercises

1. Write `DX ( "grid" -- )`, which prints both the distance in miles and the heading from your locator.
2. Change `QUIZ` to send digits as well as letters.
3. Add a word `CQ ( -- )` to the keyer, which calls CQ three times with your own call.
4. Write `BAND@ ( -- )`, which reads the radio's frequency and prints its band, using `.BAND` from Chapter 4.
5. Make `QSO` read the frequency from the radio with `RIG-FREQ@` and log it as an extra field.
6. Write `QSOS ( -- n )`, which counts the contacts in the log, using `COUNT-LINES` from Chapter 10.

## Chapter 21. When Things Go Wrong

Every programmer makes mistakes; good programmers find them quickly. This chapter explains ZeroForth's error messages, shows how to hunt down a bug, and collects the habits that keep bugs away.

### Reading an error

An error stops the program, empties the stacks and tells you what happened. At the prompt, the word at fault is underlined:

```
1 0 /
    ^ division by zero
```

In a file, you also get the file name and line number, and the line itself:

```
game.fs:12: SQUARRE ? undefined word
  10 SQUARRE
     ^^^^^^^
```

If you loaded the file with Ctrl+R, the editor opens at that line with the message at the bottom. Fix the line, and press Ctrl+R again.

### Common messages

| Message | Usual cause |
| --- | --- |
| `? undefined word` | a typing mistake, a missing space, or a word from a file you haven't loaded |
| `stack underflow` | a word wanted more numbers than the stack held |
| `stack overflow` | a loop that leaves a number behind on every pass |
| `return stack overflow` | a word that calls itself for ever |
| `interpreting a compile-only word` | a word such as `[CHAR]` or `THEN` used outside a definition |
| `control structure mismatch` | an `IF` without `THEN`, or a `DO` without `LOOP` |
| `division by zero` | `/` or `MOD` with 0 on top |
| `invalid memory address` | `@` or `!` with something that isn't an address |
| `floating-point stack underflow` | `F.` or `F+` with too few floats |
| `non-existent file` | `INCLUDE` with a wrong name |
| `the file ended inside a definition` | a `:` without its `;` |
| `user interrupt` | you pressed Ctrl+C |

Appendix C lists every error code. Two more messages are only warnings. `redefined NAME` means a new word hides an old one, and `task NAME: message` means a background task stopped with an error.

### Where the mistake really is

The underline shows where an error was noticed, which isn't always where the mistake was made:

```
: CUBE ( n -- n^3 )  DUP * * ;
3 CUBE .
       ^ stack underflow
```

The mistake is in `CUBE`: `DUP *` leaves one number, and the second `*` needs two. That `*` quietly used up the number below, and `.` was the first word to find the stack empty. The fix is `DUP DUP * *`.

So when an error makes no sense where it points, look at the words that ran just before.

### Watching the stack

Most Forth bugs are stack bugs: a word that leaves too many numbers, or too few, or the right ones in the wrong order. `.S` is your best friend. After testing a word, look at what is left:

```
: SUM-SQUARES ( a b -- n )  DUP * SWAP DUP * ;
3 4 SUM-SQUARES .  9  ok
.S  <1> 16  ok
```

The answer should be 25, and a 16 is left over: the word forgot its final `+`. Comparing what `.S` shows with the stack diagram finds the bug at once.

When a word is long, put `CR .S` inside it for a moment, to watch the stack as it runs:

```
: SUM-SQUARES ( a b -- n )  DUP * CR .S  SWAP DUP * CR .S  + ;
```

Take the extra words out when the bug is fixed. `F.S` does the same for the float stack.

### More tools

| Tool | Use |
| --- | --- |
| `SEE word` | shows how a word was compiled; checks that the code is what you meant |
| `LOCATE word` | opens the editor where a word is defined |
| `addr n DUMP` | shows memory, for checking arrays and strings |
| `DEPTH` | the number of items on the stack, for checks inside a program |
| `HELP word` | what a built-in word expects and leaves |

`HELP` is worth checking whenever a built-in word misbehaves. Many bugs come from giving a word its inputs in the wrong order.

### Mistakes everyone makes

**Forgetting that `IF` eats its flag.** Test a copy, `DUP 0< IF`, when you still need the number.

**Getting `!` backwards.** It is value first, then address: `5 SCORE !`. A missing `!` leaves an address on the stack:

```
VARIABLE TOTAL
: ADD ( n -- )  TOTAL @ + TOTAL ;
0 TOTAL !  5 ADD .S  <2> 5 140540110974936  ok
```

The big number is the address of `TOTAL`, left for a `!` that never came. The fix is `TOTAL @ + TOTAL !`, or just `TOTAL +!`.

**Using up a string.** Most string words consume their string. `UPPER TYPE` fails because `UPPER` leaves nothing for `TYPE`; write `2DUP UPPER TYPE`.

**Counting the wrong way.** `DO` takes the limit first and the start second, so `0 10 DO` counts down only with a negative `+LOOP`. Use `?DO` whenever the count can be zero.

**Leaving the number base in hexadecimal.** If numbers look strange, look at the status bar: it shows `HEX` when `BASE` is 16. `DECIMAL` puts it back.

**Unbalanced return stack.** Chapter 22 introduces `>R` and `R>`, which park numbers on the return stack. Every `>R` needs its `R>` in the same word. Otherwise the word returns to a number instead of its caller, and the result is usually `invalid memory address`.

### Good Forth style

Forth gives you a lot of freedom, and style is how you keep it under control. These habits make bugs rarer and easier to find:

1. **Keep words short.** One to three lines, doing one job. If you can't name a word easily, it probably does two jobs.
2. **Write the stack diagram first,** then the code, and check that they agree.
3. **Keep the stack shallow.** Juggling more than three items is a sign that a word needs splitting, a structure, or locals.
4. **Name things well,** and follow the conventions: `.` prints, `?` asks, `@` fetches, `!` stores, `>` converts.
5. **Name your numbers.** `GWIDTH 2/` explains itself; 160 doesn't.
6. **Test each word as you write it,** at the prompt, before building on it.
7. **Comment the why,** not the what. The code already says what it does.
8. **Start each file with a marker,** so that reloading it starts clean.

Lay definitions out consistently, too. Start each `:` at the left margin, put the stack comment on the first line, and indent the body by two spaces. Two spaces between phrases help the eye group the words that work together.

### Exercises

Each of these words has a bug. Find it, explain it, and fix it.

1. `: COUNTDOWN ( n -- )  0 DO I . -1 +LOOP ;`
2. `: SHOUT ( c-addr u -- )  UPPER TYPE ;`
3. `: TEN-STARS ( -- )  10 0 DO [CHAR] * EMIT ;`
4. `: AVERAGE ( a b -- avg )  + 2 / . ;` is used as `3 5 AVERAGE 10 * .`
5. `: SQUARES ( n -- )  0 DO I DUP * LOOP ;` is meant to print the squares.

## Chapter 22. How Forth Works

Forth is simple enough that you can understand all of it, down to the machine. This chapter looks inside: how words are stored, how they run, and how the compiler is built from ordinary words.

### The dictionary

Every word lives in the **dictionary**, one after another in memory. Each entry has two parts. The **header** holds the name, a link to the previous word, flags such as "immediate", and the file and line it came from. The **body** holds what the word is: code for a definition, a number for a constant, the data of a variable.

Between them sits the **code field**, the one cell that says how to run the word. A word's execution token is the address of its code field, so `'` simply finds that address:

```
' SQUARE .  140285920517488  ok
' SQUARE >NAME ID.  SQUARE ok
```

`>BODY` goes from the xt to the body, and `>NAME` back to the header. To find a word by name quickly, ZeroForth keeps a hash table of all the names, so the size of the dictionary doesn't slow down loading.

### Threaded code

What does the body of a colon definition hold? Look with `DUMP`:

```
: SQUARE ( n -- n*n )  DUP * ;
' SQUARE >BODY 3 CELLS DUMP
7F96DC759D80 50 97 74 DC 96 7F 00 00 90 9F 74 DC 96 7F 00 00 P.t.......t.....
7F96DC759D90 78 90 74 DC 96 7F 00 00                         x.t.....
' DUP H. ' * H. ' EXIT H.  $7F96DC749750 $7F96DC749F90 $7F96DC74BF68  ok
```

The body is three cells, each an address. The first is the xt of `DUP`, the second the xt of `*`, and the last points to the code that `EXIT` runs: `;` compiled it to end the word. (The bytes are stored lowest first, so read each cell backwards.) A colon definition is just a list of the words it uses. This is called **threaded code**, because the words are strung together like beads on a thread.

Running such a list takes a tiny loop, the **inner interpreter**. It keeps a pointer to the next cell, called IP. Each step fetches the xt at IP, moves IP on, and jumps to the code that xt names. A colon definition's code saves IP and starts on its own list; `EXIT` restores the saved IP. Words written in C, such as `DUP` and `*`, do their work and go straight on to the next step.

![SQUARE in the dictionary: header, code field and a body of three execution tokens](img/threaded-code.png)

Each cell of the body points at another word's code, and the inner interpreter walks down the list one cell at a time.

A number in a definition becomes two cells: the xt of a word that pushes the next cell, followed by the number itself. `: TEN 10 ;` compiles exactly that, then `EXIT`.

### The return stack

The saved IPs go on the **return stack**, Forth's second stack. When `CUBE` calls `SQUARE`, the place to come back to in `CUBE` is pushed there, and `EXIT` pops it.

You can borrow the return stack to park a number for a moment. `>R` moves a number from the data stack to the return stack, `R>` moves it back, and `R@` copies it:

```
: 3DUP ( a b c -- a b c a b c )  >R 2DUP R@ -ROT R> ;
1 2 3 3DUP .S  <6> 1 2 3 1 2 3  ok
```

The rules follow from what the return stack is for. Every `>R` needs its `R>` in the same word, before the word ends; otherwise `EXIT` returns to your number, which usually means `invalid memory address`. `DO` loops keep their count and limit on the return stack too, so `I` gives the wrong answer while you have something parked there, and `UNLOOP` must remove them before an `EXIT`.

### Interpreting and compiling

The **outer interpreter** is the loop you talk to at the prompt. It reads a word, looks it up, and either runs it or compiles it, depending on the variable `STATE`. ZeroForth writes this loop in Forth itself, and `SEE` shows it:

```
SEE INTERPRET
: INTERPRET
  BEGIN (INTERPRET-STEP) ?DUP
  WHILE
    EXECUTE ?STACK
  REPEAT ;
```

`(INTERPRET-STEP)` parses one word and decides what to do with it. When `STATE` is 0, a word is run and a number is pushed. When `STATE` is true, a word's xt is added to the definition with `,` and a number is compiled as a literal. Only **immediate** words run in both states.

`:` makes a header, hidden until the definition is finished, and sets `STATE` to true. `;` compiles `EXIT`, reveals the word and sets `STATE` back to 0. You can watch `STATE` change with an immediate word:

```
: STATE? ( -- )  STATE @ . ; IMMEDIATE
STATE?  0  ok
: T STATE? ;  -1  ok
```

The control structures are immediate words that compile branches. `SEE IF` shows the whole trick:

```
SEE IF
: IF ['] (?BRANCH) COMPILE, HERE 0 , ;  IMMEDIATE COMPILE-ONLY
```

`IF` compiles a conditional branch followed by an empty cell, and leaves that cell's address on the stack. `THEN` later stores the right destination into it. So the compiler isn't a separate program: it is a set of ordinary words, and Chapter 12's `UNLESS` extended it the same way.

### Inside ZeroForth

ZeroForth itself is a C program. Its inner interpreter is a short loop of indirect-threaded code, with the top of the stack kept in a processor register for speed. About two thirds of its 900 or so words, the ones that must be fast or that talk to Linux, are written in C. The rest, including the outer interpreter, `CATCH` and `THROW`, `QUIT` and the number formatting, are written in Forth, in a file called `kernel.fs` that is compiled every time ZeroForth starts.

Some other details:

- Cells are 64 bits, and addresses are real memory addresses. The dictionary is 32 MB.
- The stacks have guard pages around them. Running off either end of a stack touches a guard page, and ZeroForth turns the fault into an error instead of crashing. A bad address in `@` is caught the same way.
- Control structures at the prompt are compiled into a scratch definition, which runs as soon as the structure is complete and is then thrown away.
- The screen, keyboard and sound run in a separate thread, so drawing and music continue smoothly while Forth computes.
- The glossary that `HELP` shows is built into the program.

The whole source is free to read and change, under the MIT licence. Reading it is a good next step: start with `kernel.fs`, which is Forth, and then the inner interpreter in `vm.c`.

### Where to go next

You now know enough Forth to write almost anything. Some places to go from here:

- **The Forth standard**, at forth-standard.org, describes every standard word precisely, with tests.
- **Starting Forth** and **Thinking Forth**, both by Leo Brodie, are classics. The first teaches the language; the second teaches how to think in it, and is worth reading whatever language you use.
- **The examples** in `~/forth/examples` show every part of ZeroForth working. Change them, break them, and make them your own.

### Exercises

1. Use `DUMP` to look at the body of `: TEN 10 ;`. Which cell holds the 10?
2. Write `3DROP ( a b c -- )` and `ROT3 ( a b c -- b c a )` using `>R` and `R>`.
3. Write `TIMES ( n xt -- )`, which runs a word n times. Use the return stack to keep the xt out of the way.
4. Use `SEE` on some built-in words, such as `CONSTANT`, `ACCEPT` and `MS`. Which are written in Forth?

## Appendix A. Keyboard Reference

The CardputerZero's keyboard has letters, digits and a few special keys. Everything else is on two layers, **sym** and **fn**.

Tap sym or fn, then the key. Tap it twice to lock the layer for several keys, and once more to unlock it. You can also hold sym or fn down while you press keys. The status bar shows SYM, FN, SHIFT, CAPS, CTRL and ALT while they are on.

### The sym layer

| Keys | Give | Keys | Give | Keys | Give |
| --- | --- | --- | --- | --- | --- |
| sym+1 | `!` | sym+2 | `@` | sym+3 | `#` |
| sym+4 | `$` | sym+5 | `%` | sym+6 | `^` |
| sym+7 | `&` | sym+8 | `*` | sym+9 | `(` |
| sym+0 | `)` | sym+Q | `~` | sym+W | `` ` `` |
| sym+E | `_` | sym+R | `-` | sym+T | `+` |
| sym+Y | `=` | sym+U | `[` | sym+I | `]` |
| sym+O | `{` | sym+P | `}` | sym+A | `;` |
| sym+S | `:` | sym+D | `'` | sym+G | `"` |
| sym+H | `<` | sym+J | `>` | sym+K | `\` |
| sym+L | `\|` | sym+V | `,` | sym+B | `.` |
| sym+N | `/` | sym+M | `?` |  |  |

### The fn layer

| Keys | Give | EKEY name |
| --- | --- | --- |
| fn+F, fn+X, fn+Z, fn+C | Up, Down, Left, Right | `K-UP` `K-DOWN` `K-LEFT` `K-RIGHT` |
| fn+K, fn+N | Home, End | `K-HOME` `K-END` |
| fn+L, fn+M | Page Up, Page Down | `K-PRIOR` `K-NEXT` |
| fn+B, fn+Backspace | Insert, Delete | `K-INSERT` `K-DELETE` |
| fn+1 to fn+0 | F1 to F10 | `K-F1` to `K-F10` |
| fn+O, fn+P | F11, F12 | `K-F11` `K-F12` |
| fn+H | Help | `K-HELP` |
| fn+J | Screenshot | `K-PRINT` |
| fn+A, fn+S, fn+D | Mute, volume down, volume up | `K-MUTE` `K-VOLUME-DOWN` `K-VOLUME-UP` |
| fn+U, fn+I | Brightness down, up | `K-BRIGHTNESS-DOWN` `K-BRIGHTNESS-UP` |
| fn+Q, fn+W, fn+E | Play, previous, next | `K-PLAY` `K-PREV` `K-NEXT-TRACK` |

The other keys your programs see are `K-ENTER` (13), `K-ESC` (27), `K-BACKSPACE` (8) and `K-TAB` (9). With Shift, Ctrl or Alt held, `EKEY` adds `K-SHIFT-MASK`, `K-CTRL-MASK` or `K-ALT-MASK` to a key's code.

### Keys that always work

These keys work everywhere, even while a program runs:

| Keys | Do |
| --- | --- |
| Ctrl+C | stops the running program |
| fn+J | saves a screenshot in `~/forth/screenshots` |
| fn+H | shows the help screen |
| fn+A, fn+S, fn+D | mute, volume down, volume up |
| fn+U, fn+I | brightness down, up |

### At the prompt

| Keys | Do |
| --- | --- |
| Enter | runs the line |
| Up, Down | earlier and later lines from the history |
| Tab | completes the word before the cursor; Tab again for the next match |
| Left, Right | move by a character; with Ctrl, by a word |
| Home or Ctrl+A, End or Ctrl+E | start and end of the line |
| Backspace, Delete | delete a character |
| Ctrl+K, Ctrl+U, Ctrl+W | cut to the end, to the start, the word before |
| Ctrl+Y | pastes what was cut |
| Esc | clears the line |
| Ctrl+L | clears the screen |
| Page Up, Page Down | scroll back through earlier output; with Shift, a screen at a time |
| F2 | text size: small, normal, large |
| F3 | view: text, split, graphics |
| F4 | status bar on or off |
| Hold Esc | leaves ZeroForth |

### In the editor

| Keys | Do |
| --- | --- |
| Arrows, Home, End, Page Up, Page Down | move |
| Ctrl+Left, Ctrl+Right | move by a word |
| Ctrl+Up, Ctrl+Down | top and bottom of the file |
| Shift with a movement, or Ctrl+B then a movement | select |
| Ctrl+A | select everything |
| Ctrl+X, Ctrl+C, Ctrl+V | cut, copy, paste; the whole line when nothing is selected |
| Ctrl+K, Ctrl+D | cut the line, duplicate the line |
| Ctrl+Z, Ctrl+Y | undo, redo |
| Ctrl+F, Ctrl+N, Ctrl+P | find, next, previous |
| Ctrl+E | replace all |
| Ctrl+G | go to a line |
| Ctrl+L | line numbers on or off |
| Insert | overwrite mode |
| Tab | two spaces |
| F1 | the list of keys |
| F2 | text size |
| Ctrl+S | save |
| Ctrl+O | save under another name |
| Ctrl+R or F5 | save, leave and load the file |
| Esc or Ctrl+Q | leave, asking about unsaved changes |

### In the block editor

| Keys | Do |
| --- | --- |
| Insert | switches between overwriting (the default) and inserting |
| Page Up, Page Down | the previous and next block |
| Ctrl+G | go to any block |
| Ctrl+K, Ctrl+Y, Ctrl+O | clear a line, delete it, open a new line |
| Ctrl+S | save |
| Ctrl+R | save and load the block |
| Esc | leave |

## Appendix B. Words by Topic

These tables list about 350 of the most useful words, grouped by what they do. ZeroForth has more than 900; `WORDS-LIKE` finds them by name, `APROPOS` searches their descriptions, and `HELP name` shows the full entry for any of them.

### Stack

| Word | Stack | Does |
| --- | --- | --- |
| `DUP` | `( x -- x x )` | Duplicate the top of the stack. |
| `DROP` | `( x -- )` | Discard the top of the stack. |
| `SWAP` | `( x1 x2 -- x2 x1 )` | Exchange the top two items. |
| `OVER` | `( x1 x2 -- x1 x2 x1 )` | Copy the second item to the top. |
| `ROT` | `( x1 x2 x3 -- x2 x3 x1 )` | Rotate the third item to the top. |
| `-ROT` | `( x1 x2 x3 -- x3 x1 x2 )` | Rotate the top item down to third place; the opposite of ROT. |
| `NIP` | `( x1 x2 -- x2 )` | Discard the second item. |
| `TUCK` | `( x1 x2 -- x2 x1 x2 )` | Copy the top item below the second. |
| `PICK` | `( xu ... x0 u -- xu ... x0 xu )` | Copy the u-th item (0 PICK is DUP, 1 PICK is OVER). |
| `DEPTH` | `( -- +n )` | The number of items on the data stack before DEPTH ran. |
| `?DUP` | `( x -- 0 \| x x )` | Duplicate x if it is not zero. |
| `2DUP` | `( x1 x2 -- x1 x2 x1 x2 )` | Duplicate the top pair. |
| `2DROP` | `( x1 x2 -- )` | Discard the top pair. |
| `2SWAP` | `( x1 x2 x3 x4 -- x3 x4 x1 x2 )` | Exchange the top two pairs. |
| `2OVER` | `( x1 x2 x3 x4 -- x1 x2 x3 x4 x1 x2 )` | Copy the second pair to the top. |
| `>R` | `( x -- ) ( R: -- x )` | Move x to the return stack. |
| `R>` | `( -- x ) ( R: x -- )` | Move the top of the return stack to the data stack. |
| `R@` | `( -- x ) ( R: x -- x )` | Copy the top of the return stack. |

### Arithmetic

| Word | Stack | Does |
| --- | --- | --- |
| `+` | `( n1 n2 -- n3 )` | Add. |
| `-` | `( n1 n2 -- n3 )` | Subtract n2 from n1. |
| `*` | `( n1 n2 -- n3 )` | Multiply. |
| `/` | `( n1 n2 -- n3 )` | Divide n1 by n2, rounding towards zero. |
| `MOD` | `( n1 n2 -- n3 )` | The remainder of n1 / n2; it has the sign of n1. |
| `/MOD` | `( n1 n2 -- rem quot )` | Divide, giving remainder and quotient. |
| `*/` | `( n1 n2 n3 -- n4 )` | Multiply, then divide, with a double-cell product in between. |
| `NEGATE` | `( n1 -- n2 )` | Change the sign. |
| `ABS` | `( n -- u )` | Absolute value. |
| `MIN` | `( n1 n2 -- n3 )` | The smaller of two signed numbers. |
| `MAX` | `( n1 n2 -- n3 )` | The larger of two signed numbers. |
| `1+` | `( n1 -- n2 )` | Add one. |
| `1-` | `( n1 -- n2 )` | Subtract one. |
| `2*` | `( x1 -- x2 )` | Shift left one bit (multiply by two). |
| `2/` | `( x1 -- x2 )` | Arithmetic shift right one bit (divide by two, rounding down). |
| `M*` | `( n1 n2 -- d )` | Signed multiply giving a double-cell product. |
| `FM/MOD` | `( d n1 -- rem quot )` | Floored division of a double: the quotient rounds towards negative infinity. |

### Comparison and logic

| Word | Stack | Does |
| --- | --- | --- |
| `=` | `( x1 x2 -- flag )` | True if equal. |
| `<>` | `( x1 x2 -- flag )` | True if not equal. |
| `<` | `( n1 n2 -- flag )` | True if n1 is less than n2 (signed). |
| `>` | `( n1 n2 -- flag )` | True if n1 is greater than n2 (signed). |
| `<=` | `( n1 n2 -- flag )` | True if n1 is less than or equal to n2. |
| `>=` | `( n1 n2 -- flag )` | True if n1 is greater than or equal to n2. |
| `0=` | `( x -- flag )` | True if x is zero. |
| `0<>` | `( x -- flag )` | True if x is not zero. |
| `0<` | `( n -- flag )` | True if n is negative. |
| `0>` | `( n -- flag )` | True if n is greater than zero. |
| `U<` | `( u1 u2 -- flag )` | True if u1 is less than u2 (unsigned). |
| `WITHIN` | `( n1 n2 n3 -- flag )` | True if n2 is at most n1 and n1 is less than n3. |
| `AND` | `( x1 x2 -- x3 )` | Bitwise and. |
| `OR` | `( x1 x2 -- x3 )` | Bitwise or. |
| `XOR` | `( x1 x2 -- x3 )` | Bitwise exclusive or. |
| `INVERT` | `( x1 -- x2 )` | Invert every bit. |
| `LSHIFT` | `( x1 u -- x2 )` | Shift left u bits. |
| `RSHIFT` | `( x1 u -- x2 )` | Logical shift right u bits; zeros come in from the left. |
| `TRUE` | `( -- -1 )` | The true flag: all bits set. |
| `FALSE` | `( -- 0 )` | The false flag. |

### Defining words

| Word | Stack | Does |
| --- | --- | --- |
| `:` | `( "name" -- colon-sys )` | Start a new definition called name. |
| `;` | `( colon-sys -- )` | End a definition and make it findable. |
| `CONSTANT` | `( x "name" -- )` | Make a word that pushes x. |
| `VARIABLE` | `( "name" -- )` | Make a variable; name pushes its address. |
| `VALUE` | `( x "name" -- )` | Make a word that pushes x; TO name changes it. |
| `TO` | `( x "name" -- )` | Change a VALUE, FVALUE, 2VALUE or local. |
| `+TO` | `( n "name" -- )` | Add n to a VALUE or local. |
| `CREATE` | `( "name" -- )` | Make a word that pushes the address of the data space that follows it. |
| `DOES>` | `( -- )` | Give the latest CREATEd word run-time behaviour, with its data address on the stack. |
| `DEFER` | `( "name" -- )` | Make a word whose action is set later with IS. |
| `IS` | `( xt "name" -- )` | Set the action of a deferred word. |
| `:NONAME` | `( -- xt colon-sys )` | Start a definition without a name; ; leaves its xt. |
| `IMMEDIATE` | `( -- )` | Make the latest definition run even while compiling. |
| `POSTPONE` | `( "name" -- )` | Compile the compilation behaviour of name, so an immediate word can compile other words. |
| `MARKER` | `( "name" -- )` | Make a word that, when run, forgets itself and everything defined after it. |
| `BEGIN-STRUCTURE` | `( "name" -- struct-sys 0 )` | Start a structure definition; name pushes the size when it is finished. |
| `FIELD:` | `( n1 "name" -- n2 )` | A cell-sized, cell-aligned field. |
| `CFIELD:` | `( n1 "name" -- n2 )` | A one-byte field. |
| `END-STRUCTURE` | `( struct-sys +n -- )` | Finish a structure definition. |
| `{:` | `( "args \| locals -- outputs :}" -- )` | Declare local variables. |

### Control

| Word | Stack | Does |
| --- | --- | --- |
| `IF` | `( flag -- )` | Run the code up to ELSE or THEN only if flag is true. |
| `ELSE` | `( -- )` | Start the code that runs when IF's flag was false. |
| `THEN` | `( -- )` | End an IF. |
| `CASE` | `( x -- x )` | Start a CASE structure, which ends with ENDCASE. |
| `OF` | `( x1 x2 -- \| x1 )` | If x1 = x2, drop both and run up to ENDOF; otherwise keep x1. |
| `ENDOF` | `( -- )` | End an OF clause. |
| `ENDCASE` | `( x -- )` | End a CASE, dropping the selector. |
| `DO` | `( n1 n2 -- )` | Start a counted loop from n2 up to n1-1. |
| `?DO` | `( n1 n2 -- )` | Like DO, but skip the loop entirely when n1 = n2. |
| `LOOP` | `( -- )` | Add one to the index and go back to DO until it reaches the limit. |
| `+LOOP` | `( n -- )` | Add n to the index; stop when it crosses the boundary between limit-1 and limit. |
| `I` | `( -- n )` | The index of the innermost DO loop. |
| `J` | `( -- n )` | The index of the next outer DO loop. |
| `LEAVE` | `( -- )` | Leave the innermost DO loop at once. |
| `UNLOOP` | `( -- )` | Drop the loop parameters, before EXIT inside a DO loop. |
| `EXIT` | `( -- )` | Leave the current definition. |
| `?EXIT` | `( flag -- )` | Leave the current definition if flag is true. |
| `BEGIN` | `( -- )` | Start a loop that ends with UNTIL, AGAIN or REPEAT. |
| `UNTIL` | `( flag -- )` | Go back to BEGIN until flag is true. |
| `WHILE` | `( flag -- )` | Leave a BEGIN loop after REPEAT if flag is false. |
| `REPEAT` | `( -- )` | Go back to BEGIN. |
| `AGAIN` | `( -- )` | Go back to BEGIN for ever (leave with EXIT, THROW or Ctrl+C). |
| `RECURSE` | `( -- )` | Call the definition being compiled. |
| `EXECUTE` | `( i*x xt -- j*x )` | Run the word whose execution token is xt. |
| `'` | `( "name" -- xt )` | The execution token of name. |
| `[']` | `( "name" -- xt )` | Compile the execution token of name as a literal. |

### Memory

| Word | Stack | Does |
| --- | --- | --- |
| `@` | `( a-addr -- x )` | Fetch a cell. |
| `!` | `( x a-addr -- )` | Store a cell. |
| `+!` | `( n a-addr -- )` | Add n to the cell at a-addr. |
| `C@` | `( c-addr -- char )` | Fetch a byte. |
| `C!` | `( char c-addr -- )` | Store a byte. |
| `2@` | `( a-addr -- x1 x2 )` | Fetch a pair: x2 from a-addr, x1 from the next cell. |
| `2!` | `( x1 x2 a-addr -- )` | Store a pair: x2 at a-addr, x1 in the next cell. |
| `HERE` | `( -- addr )` | The next free address in the dictionary. |
| `,` | `( x -- )` | Reserve a cell and store x in it. |
| `C,` | `( char -- )` | Reserve a byte and store char in it. |
| `ALLOT` | `( n -- )` | Reserve n bytes of dictionary space. |
| `CELLS` | `( n1 -- n2 )` | Convert a number of cells to bytes. |
| `ALLOCATE` | `( u -- a-addr ior )` | Get u bytes of heap memory. |
| `FREE` | `( a-addr -- ior )` | Give back memory from ALLOCATE. |
| `MOVE` | `( addr1 addr2 u -- )` | Copy u bytes from addr1 to addr2; overlapping areas are handled. |
| `FILL` | `( c-addr u char -- )` | Store char in u bytes. |
| `ERASE` | `( addr u -- )` | Store zero in u bytes. |
| `ON` | `( a-addr -- )` | Store true (-1) at a-addr. |
| `OFF` | `( a-addr -- )` | Store false (0) at a-addr. |
| `DUMP` | `( addr u -- )` | Show memory in hexadecimal and as characters. |
| `UNUSED` | `( -- u )` | The number of bytes left in the dictionary. |

### Characters and strings

| Word | Stack | Does |
| --- | --- | --- |
| `EMIT` | `( char -- )` | Print one character. |
| `TYPE` | `( c-addr u -- )` | Print a string. |
| `CR` | `( -- )` | Start a new line. |
| `SPACE` | `( -- )` | Print a space. |
| `SPACES` | `( n -- )` | Print n spaces. |
| `."` | `( "text<quote>" -- )` | Print text. |
| `S"` | `( "text<quote>" -- c-addr u )` | A string. |
| `S\"` | `( "text<quote>" -- c-addr u )` | A string with escapes, such as `\n` for a new line and `\"` for a quote. |
| `CHAR` | `( "c" -- char )` | The first character of the next word. |
| `[CHAR]` | `( "c" -- )` | Compile the first character of the next word as a literal. |
| `COUNT` | `( c-addr1 -- c-addr2 u )` | Turn a counted string (length byte first) into an address and length. |
| `/STRING` | `( c-addr1 u1 n -- c-addr2 u2 )` | Remove n characters from the start of a string. |
| `-TRAILING` | `( c-addr u1 -- c-addr u2 )` | Remove trailing spaces. |
| `COMPARE` | `( c-addr1 u1 c-addr2 u2 -- n )` | Compare two strings: 0 if equal, -1 if the first sorts first, else 1. |
| `SEARCH` | `( c-addr1 u1 c-addr2 u2 -- c-addr3 u3 flag )` | Look for string 2 in string 1. |
| `STR=` | `( c-addr1 u1 c-addr2 u2 -- flag )` | True if two strings are the same. |
| `STRING-PREFIX?` | `( c-addr1 u1 c-addr2 u2 -- flag )` | True if string 1 starts with string 2. |
| `UPPER` | `( c-addr u -- )` | Convert a string to upper case in place. |
| `TOUPPER` | `( char1 -- char2 )` | Upper case of a character. |
| `BOUNDS` | `( addr u -- addr+u addr )` | Turn an address and length into DO loop limits. |
| `PAD` | `( -- c-addr )` | A 1024-byte scratch buffer, separate for each task. |

### Numbers

| Word | Stack | Does |
| --- | --- | --- |
| `.` | `( n -- )` | Print n in the current BASE, then a space. |
| `U.` | `( u -- )` | Print an unsigned number. |
| `.R` | `( n1 n2 -- )` | Print n1 right-aligned in a field n2 characters wide. |
| `D.` | `( d -- )` | Print a double number. |
| `H.` | `( u -- )` | Print u in hexadecimal with a `$` in front, whatever BASE is. |
| `.BIN` | `( u -- )` | Print u in binary. |
| `DEC.` | `( n -- )` | Print n in decimal, whatever BASE is. |
| `BASE` | `( -- a-addr )` | The number base used for input and output (2 to 36). |
| `DECIMAL` | `( -- )` | Set BASE to 10. |
| `HEX` | `( -- )` | Set BASE to 16. |
| `BINARY` | `( -- )` | Set BASE to 2. |
| `<#` | `( -- )` | Start pictured number output: digits are added right to left. |
| `#` | `( ud1 -- ud2 )` | Add the next digit of ud1 to the picture. |
| `#S` | `( ud1 -- ud2 )` | Add all the remaining digits (at least one). |
| `HOLD` | `( char -- )` | Add a character to the picture. |
| `HOLDS` | `( c-addr u -- )` | Add a string to the picture. |
| `SIGN` | `( n -- )` | Add a minus sign to the picture if n is negative. |
| `#>` | `( xd -- c-addr u )` | End the picture and return the string. |
| `S>NUMBER?` | `( c-addr u -- d flag )` | Convert a whole string, with all the number prefixes. |

### Floating point

| Word | Stack | Does |
| --- | --- | --- |
| `F+` | `( F: r1 r2 -- r3 )` | Add. |
| `F-` | `( F: r1 r2 -- r3 )` | Subtract r2 from r1. |
| `F*` | `( F: r1 r2 -- r3 )` | Multiply. |
| `F/` | `( F: r1 r2 -- r3 )` | Divide r1 by r2 (division by zero gives an infinity). |
| `FSQRT` | `( F: r1 -- r2 )` | Square root. |
| `F**` | `( F: r1 r2 -- r3 )` | r1 to the power r2. |
| `FLOG` | `( F: r1 -- r2 )` | Base-10 logarithm. |
| `FSIN` | `( F: r1 -- r2 )` | Sine of r1 radians. |
| `FCOS` | `( F: r1 -- r2 )` | Cosine of r1 radians. |
| `FATAN2` | `( F: r1 r2 -- r3 )` | The angle of the point (r2, r1): arc tangent of r1/r2 in the right quadrant. |
| `PI` | `( F: -- r )` | 3.14159265358979... |
| `DEG>RAD` | `( F: r1 -- r2 )` | Convert degrees to radians. |
| `RAD>DEG` | `( F: r1 -- r2 )` | Convert radians to degrees. |
| `S>F` | `( n -- ) ( F: -- r )` | Convert a single number to a float. |
| `F>S` | `( -- n ) ( F: r -- )` | Convert a float to a single number, rounding towards zero. |
| `FROUND` | `( F: r1 -- r2 )` | Round to the nearest whole number (halves to even). |
| `F.` | `( F: r -- )` | Print a float in plain notation with PRECISION significant digits. |
| `F.R` | `( n -- ) ( F: r -- )` | Print a float with n digits after the decimal point. |
| `FS.` | `( F: r -- )` | Print a float in scientific notation (1.5E3). |
| `FE.` | `( F: r -- )` | Print a float in engineering notation: the exponent is a multiple of 3. |
| `F.S` | `( -- )` | Show the float stack. |
| `FDUP` | `( F: r -- r r )` | Duplicate. |
| `FDROP` | `( F: r -- )` | Discard. |
| `FSWAP` | `( F: r1 r2 -- r2 r1 )` | Exchange. |
| `FVARIABLE` | `( "name" -- )` | Make a float variable. |
| `FCONSTANT` | `( "name" -- ) ( F: r -- )` | Make a float constant. |
| `FVALUE` | `( "name" -- ) ( F: r -- )` | Make a float value; TO name changes it. |
| `F@` | `( f-addr -- ) ( F: -- r )` | Fetch a float. |
| `F!` | `( f-addr -- ) ( F: r -- )` | Store a float. |

### Keyboard and text screen

| Word | Stack | Does |
| --- | --- | --- |
| `KEY` | `( -- char )` | Wait for a key and return its character. |
| `KEY?` | `( -- flag )` | True if a character is waiting. |
| `EKEY` | `( -- x )` | Wait for a key event: a character, or a K- code for an arrow or function key. |
| `ACCEPT` | `( c-addr +n1 -- +n2 )` | Read a line of up to n1 characters with the line editor. |
| `KEY-DOWN?` | `( key -- flag )` | True while a key is held down, for games. |
| `PAGE` | `( -- )` | Clear the screen and put the cursor top left. |
| `AT-XY` | `( col row -- )` | Move the cursor; 0 0 is top left. |
| `FG` | `( rgb -- )` | Set the text colour, as a `$RRGGBB` number or a colour name. |
| `BG` | `( rgb -- )` | Set the text background colour. |
| `NORMAL` | `( -- )` | Back to the normal text colours and attributes. |
| `ATTR!` | `( n -- )` | Text attributes: add 1 for bold, 2 underline, 4 reverse; 0 for none. |
| `COLS` | `( -- n )` | The width of the text screen in characters (53 with the normal font). |
| `ROWS` | `( -- n )` | The height of the text screen in lines. |

### Graphics

| Word | Stack | Does |
| --- | --- | --- |
| `TEXT` | `( -- )` | Show only the text console. |
| `GRAPHICS` | `( -- )` | Show only the canvas. |
| `SPLIT` | `( n -- )` | Show the canvas with n lines of text (1 to 12) at the bottom. |
| `CLS` | `( -- )` | Fill the canvas with the PAPER colour and put the turtle home. |
| `COLOR` | `( rgb -- )` | Set the drawing colour (the pen). |
| `PAPER` | `( rgb -- )` | Set the background colour used by CLS. |
| `RGB` | `( r g b -- rgb )` | Make a colour from red, green and blue (0 to 255 each). |
| `HSV` | `( h s v -- rgb )` | Make a colour from hue (0 to 359 degrees), saturation and value (0 to 100 each). |
| `PLOT` | `( x y -- )` | Set one pixel in the drawing colour; it also becomes the start for LINETO. |
| `LINE` | `( x1 y1 x2 y2 -- )` | Draw a line. |
| `RECT` | `( x y w h -- )` | The outline of a rectangle. |
| `FILL-RECT` | `( x y w h -- )` | A filled rectangle. |
| `CIRCLE` | `( x y r -- )` | A circle centred on x y. |
| `FILL-CIRCLE` | `( x y r -- )` | A filled circle. |
| `ELLIPSE` | `( x y rx ry -- )` | An ellipse with radii rx and ry. |
| `FILL-TRIANGLE` | `( x1 y1 x2 y2 x3 y3 -- )` | A filled triangle. |
| `MOVETO` | `( x y -- )` | Set the start point for LINETO without drawing. |
| `LINETO` | `( x y -- )` | Draw a line from the last point to x y. |
| `FLOOD` | `( x y -- )` | Fill the area of the colour at x y with the drawing colour. |
| `DRAW-TEXT` | `( c-addr u x y -- )` | Draw text with x y as the top left of the first character. |
| `GFONT` | `( n -- )` | Canvas text font: 0 5x8, 1 6x12, 2 8x16, 3 12x24. |
| `TEXT-SCALE` | `( n -- )` | Draw canvas text n times bigger (1 to 16). |
| `TEXT-WIDTH` | `( c-addr u -- n )` | The width of a string in pixels with the current GFONT and TEXT-SCALE. |
| `SHOW` | `( -- )` | Copy the canvas to the screen now; until the prompt returns, the screen changes only at SHOW. |
| `AUTO-SHOW` | `( flag -- )` | True: the screen follows every change (the default). |
| `GWIDTH` | `( -- 320 )` | The width of the canvas in pixels. |
| `GHEIGHT` | `( -- 170 )` | The height of the canvas in pixels. |
| `LOAD-IMAGE` | `( c-addr u -- img )` | Load a PNG, JPEG, BMP or GIF file. |
| `DRAW-IMAGE` | `( img x y -- )` | Draw an image with its top left at x y. |
| `SAVE-CANVAS` | `( c-addr u -- )` | Save the canvas as a PNG file. |
| `SCREENSHOT` | `( -- )` | Save the screen in \~/forth/screenshots, named with the date and time. |

### Turtle

| Word | Stack | Does |
| --- | --- | --- |
| `FD` | `( n -- )` | Move forward n pixels (FORWARD). |
| `BK` | `( n -- )` | Move back n pixels (BACK). |
| `RT` | `( n -- )` | Turn right n degrees (RIGHT). |
| `LT` | `( n -- )` | Turn left n degrees (LEFT). |
| `PU` | `( -- )` | Lift the pen, to move without drawing (PENUP). |
| `PD` | `( -- )` | Put the pen down again (PENDOWN). |
| `HOME` | `( -- )` | Put the turtle in the middle facing up, without drawing. |
| `SETXY` | `( x y -- )` | Move the turtle to x y, drawing if the pen is down. |
| `SETH` | `( n -- )` | Face n degrees clockwise from up (SETHEADING). |
| `HEADING` | `( -- n )` | The turtle's direction in degrees. |
| `FFORWARD` | `( F: r -- )` | Move forward r pixels (a float), for accurate fractals. |
| `FRIGHT` | `( F: r -- )` | Turn right r degrees (a float). |

### Sound and Morse

| Word | Stack | Does |
| --- | --- | --- |
| `SOUND` | `( hz ms -- )` | Queue a note on the current voice and return at once. |
| `TONE` | `( hz ms -- )` | Play a note and wait until the voice has finished. |
| `BEEP` | `( -- )` | A short beep. |
| `SOUND-WAIT` | `( -- )` | Wait until every voice has finished (other tasks keep running). |
| `SILENCE` | `( -- )` | Stop all sound at once and empty the queues. |
| `VOICE` | `( n -- )` | Choose the voice (0 to 3) that SOUND, PLAY and MORSE use. |
| `WAVEFORM` | `( n -- )` | Choose the tone colour for the next notes, such as SINE-WAVE. |
| `LOUDNESS` | `( n -- )` | The loudness of the next notes, 0 to 100 (default 80). |
| `VOLUME` | `( n -- )` | The master volume, 0 to 100. |
| `PLAY` | `( c-addr u -- )` | Play music in the music macro language, and return at once. |
| `MORSE` | `( c-addr u -- )` | Send text as Morse code and return at once. |
| `WPM` | `( n -- )` | Morse speed in words a minute (5 to 60, default 20). |
| `FARNSWORTH` | `( n -- )` | Space the characters out to an overall n words a minute. |
| `CW-PITCH` | `( hz -- )` | The Morse tone frequency (200 to 2000 Hz, default 700). |
| `MORSE-CODE` | `( char -- c-addr u )` | The dots and dashes of a character, or an empty string. |
| `PLAY-FILE` | `( c-addr u -- )` | Play a WAV, MP3 or FLAC file in the background. |

### Files and the shell

| Word | Stack | Does |
| --- | --- | --- |
| `INCLUDE` | `( i*x "name" -- j*x )` | Load a source file. |
| `REQUIRE` | `( i*x "name" -- j*x )` | Load a file unless it has been loaded already. |
| `R/O` | `( -- fam )` | Read-only access, for OPEN-FILE and CREATE-FILE. |
| `W/O` | `( -- fam )` | Write-only access. |
| `R/W` | `( -- fam )` | Read-write access. |
| `OPEN-FILE` | `( c-addr u fam -- fileid ior )` | Open an existing file. |
| `CREATE-FILE` | `( c-addr u fam -- fileid ior )` | Create a file, or empty an existing one. |
| `CLOSE-FILE` | `( fileid -- ior )` | Close a file. |
| `READ-LINE` | `( c-addr u1 fileid -- u2 flag ior )` | Read a line without its line ending; flag is false at the end of the file. |
| `WRITE-LINE` | `( c-addr u fileid -- ior )` | Write a string and a new line. |
| `READ-FILE` | `( c-addr u1 fileid -- u2 ior )` | Read up to u1 bytes; u2 is 0 at the end of the file. |
| `WRITE-FILE` | `( c-addr u fileid -- ior )` | Write a string. |
| `FILE-SIZE` | `( fileid -- ud ior )` | The size of a file. |
| `REPOSITION-FILE` | `( ud fileid -- ior )` | Move to a position in a file. |
| `DELETE-FILE` | `( c-addr u -- ior )` | Delete a file. |
| `FILE-EXISTS?` | `( c-addr u -- flag )` | True if a file or directory exists. |
| `SLURP-FILE` | `( c-addr1 u1 -- c-addr2 u2 )` | Read a whole file into ALLOCATEd memory (FREE it when done). |
| `EDIT` | `( "name" -- )` | Edit a file full screen. |
| `LOCATE` | `( "name" -- )` | Open the editor at the definition of a word. |
| `LS` | `( "dir" -- )` | List a directory (the current one if no name is given). |
| `CD` | `( "dir" -- )` | Change the current directory; with no name, go to \~/forth. |
| `PWD` | `( -- )` | Print the current directory. |
| `CAT` | `( "file" -- )` | Print a file. |
| `SH` | `( "line" -- )` | Run the rest of the line as a shell command. |
| `SYSTEM` | `( c-addr u -- )` | Run a shell command; its output appears on the screen. |
| `OPEN-PIPE` | `( c-addr u fam -- fileid ior )` | Run a shell command with a pipe: R/O reads its output, W/O writes to its input. |
| `CLOSE-PIPE` | `( fileid -- n ior )` | Close a pipe; n is the command's exit status. |

### Blocks

| Word | Stack | Does |
| --- | --- | --- |
| `BLOCK` | `( u -- a-addr )` | The address of a 1024-byte buffer holding block u. |
| `UPDATE` | `( -- )` | Mark the last block used as changed, so it will be written back. |
| `FLUSH` | `( -- )` | Write all changed blocks and free the buffers. |
| `LIST` | `( u -- )` | Show block u as 16 numbered lines. |
| `LOAD` | `( i*x u -- j*x )` | Interpret block u. |
| `THRU` | `( i*x u1 u2 -- j*x )` | Load blocks u1 to u2. |
| `BEDIT` | `( u -- )` | Edit block u full screen: 16 lines of 64 characters. |
| `USE` | `( "file" -- )` | Use another block file. |

### Hardware

| Word | Stack | Does |
| --- | --- | --- |
| `OUTPUT` | `( pin -- )` | Make a pin an output, starting low. |
| `INPUT-PULLUP` | `( pin -- )` | Make a pin an input with the pull-up resistor on. |
| `HIGH` | `( pin -- )` | Set an output pin high. |
| `LOW` | `( pin -- )` | Set an output pin low. |
| `TOGGLE` | `( pin -- )` | Change an output pin from high to low or low to high. |
| `PIN@` | `( pin -- flag )` | True if the pin is high. |
| `I2C-SCAN` | `( -- )` | Show a table of the devices that answer on the bus. |
| `I2C-PROBE` | `( addr -- flag )` | True if a device answers at addr. |
| `I2C-REG@` | `( reg addr -- byte )` | Read one byte from a device register. |
| `I2C-READ` | `( c-addr u addr -- ior )` | Read u bytes from a device. |
| `I2C-WRITE` | `( c-addr u addr -- ior )` | Send u bytes to a device. |
| `SPI-OPEN` | `( bus cs -- ior )` | Open an SPI bus and chip select. |
| `SPI-XFER` | `( c-addr u -- ior )` | Send u bytes and replace them with the bytes received. |
| `SERIAL-OPEN` | `( c-addr u baud -- fileid ior )` | Open a serial port in raw mode (8 data bits, no parity, one stop bit). |
| `SERIAL-DTR` | `( flag fileid -- )` | Set the DTR line (often used for PTT or CW keying). |
| `IR-NEC` | `( address command -- ior )` | Send an NEC remote-control code. |
| `IR-RECEIVE` | `( -- scancode true \| false )` | A decoded remote-control code if one has arrived. |
| `BATTERY` | `( -- n )` | Battery charge in percent, or -1 if unknown. |
| `CPU-TEMP` | `( -- n )` | The processor temperature in thousandths of a degree Celsius. |
| `BACKLIGHT` | `( n -- )` | Screen brightness in percent. |
| `ACCEL` | `( F: -- x y z )` | Acceleration on three axes in m/s². |
| `GYRO` | `( F: -- x y z )` | Rotation rate on three axes in radians a second. |
| `GROVE-POWER` | `( flag -- )` | Turn the 5 V supply of the Grove port on or off. |

### Network

| Word | Stack | Does |
| --- | --- | --- |
| `TCP-CONNECT` | `( c-addr u port -- fileid ior )` | Connect to a host name or address (gives up after ten seconds). |
| `TCP-LISTEN` | `( port -- fileid ior )` | Listen for connections on a port. |
| `TCP-ACCEPT` | `( fileid1 -- fileid2 ior )` | Wait for a connection to a listening port; other tasks keep running. |
| `UDP-OPEN` | `( port -- fileid ior )` | Open a UDP port for sending and receiving; port 0 picks any free port. |
| `UDP-SEND` | `( c-addr u c-addr2 u2 port fileid -- ior )` | Send a datagram to host c-addr2 u2 at a port. |
| `UDP-RECV` | `( c-addr u fileid -- n ior )` | Receive a datagram without waiting; n is 0 if nothing has arrived. |
| `HOSTNAME` | `( -- c-addr u )` | The name of this computer. |
| `IP-ADDRESS` | `( -- c-addr u )` | This computer's first IPv4 address, or an empty string when offline. |
| `FILE-READY?` | `( fileid -- flag )` | True if data can be read without waiting. |

### Tasks and time

| Word | Stack | Does |
| --- | --- | --- |
| `TASK` | `( "name" -- )` | Make a task; name pushes it. |
| `ACTIVATE` | `( task -- )` | Start task running the rest of the current definition, and leave the definition at once. |
| `PAUSE` | `( -- )` | Let the other tasks run. |
| `MS` | `( u -- )` | Wait u milliseconds. |
| `STOP` | `( -- )` | Put the current task to sleep until WAKE. |
| `SLEEP` | `( task -- )` | Stop a task until WAKE. |
| `WAKE` | `( task -- )` | Let a sleeping task run again. |
| `KILL` | `( task -- )` | End a task. |
| `.TASKS` | `( -- )` | List the tasks and their states. |
| `TICKS` | `( -- u )` | Milliseconds since an arbitrary start, for timing. |
| `NOW` | `( -- u )` | Seconds since 1970-01-01 UTC (Unix time). |
| `TIME&DATE` | `( -- sec min hour day month year )` | The local date and time. |
| `RANDOM` | `( n -- u )` | A random number from 0 to n-1. |
| `SEED` | `( x -- )` | Restart the random numbers from x, to repeat a sequence. |

### Errors and tools

| Word | Stack | Does |
| --- | --- | --- |
| `CATCH` | `( i*x xt -- j*x 0 \| i*x n )` | Run xt; give 0, or the code of any error it threw. |
| `THROW` | `( k*x n -- k*x \| i*x n )` | If n is not zero, return to the most recent CATCH with n. |
| `ABORT"` | `( i*x x "text<quote>" -- )` | If x is not zero, show text and abort (throw -2). |
| `ERROR>TEXT` | `( n -- c-addr u )` | The message for THROW code n. |
| `.S` | `( -- )` | Show the data stack without changing it. |
| `SEE` | `( "name" -- )` | Show the definition of a word, rebuilt from its compiled code. |
| `WORDS` | `( -- )` | List the words. |
| `WORDS-LIKE` | `( "text" -- )` | List the words whose names contain text. |
| `HELP` | `( "name" -- )` | Explain a word from the glossary. |
| `APROPOS` | `( "text" -- )` | List the glossary entries that mention text. |
| `WARNINGS` | `( -- a-addr )` | A variable: while it is true, hiding a word gives a notice. |

### The libraries

These come with ZeroForth and load with `REQUIRE`. Chapter 20 shows them in use.

| Library | Words |
| --- | --- |
| `maidenhead.fs` | `LATLON>GRID` `GRID>LATLON` `GRID-DISTANCE` `GRID-BEARING` `.PATH` `KM>MILES` |
| `rigctl.fs` | `RIG-OPEN` `RIG-CLOSE` `RIG-FREQ@` `RIG-FREQ!` `RIG-MODE@` `RIG-MODE!` `RIG-PTT!` `RIG-PTT@` `RIG-STRENGTH@` `.MHZ` |
| `civ.fs` | `CIV-OPEN` `CIV-CLOSE` `CIV-FREQ@` `CIV-FREQ!` `CIV-MODE@` `CIV-MODE!` `.CIV-MODE` `.MHZ` |

## Appendix C. Error Codes

Every error has a number, which `CATCH` gives you and `THROW` sends. The standard codes are negative, from -1 to -79; ZeroForth adds system errors and a few of its own. `n ERROR>TEXT TYPE` prints the message for any code.

For errors of your own, throw positive numbers. An uncaught positive code shows as `error 42`.

### The codes you will meet

| Code | Message | Usual cause |
| --- | --- | --- |
| -1 | aborted | `ABORT` |
| -2 | aborted | `ABORT"`, which shows its own message instead |
| -3 | stack overflow | a loop that leaves a number behind every time |
| -4 | stack underflow | a word that needs more numbers than the stack holds |
| -5 | return stack overflow | a word that calls itself for ever |
| -6 | return stack underflow | an `R>` with nothing to take |
| -9 | invalid memory address | `@` or `!` with a number that isn't an address |
| -10 | division by zero | `/` or `MOD` with 0 on top |
| -13 | undefined word | a typing mistake, or a word not yet loaded |
| -14 | interpreting a compile-only word | `[CHAR]`, `[']` or `THEN` outside a definition |
| -16 | attempt to use zero-length string as a name | `:` or `CREATE` at the end of a line, with no name after it |
| -22 | control structure mismatch | `IF` without `THEN`, `DO` without `LOOP`, and so on |
| -24 | invalid numeric argument | a number out of range for a word |
| -28 | user interrupt | Ctrl+C |
| -38 | non-existent file | `INCLUDE` with a wrong file name |
| -45 | floating-point stack underflow | a float word with too few floats |
| -59 | ALLOCATE failed | not enough memory |

### All the standard codes

| Code | Message | Code | Message |
| --- | --- | --- | --- |
| -1 | aborted | -41 | loss of precision |
| -2 | aborted | -42 | floating-point divide by zero |
| -3 | stack overflow | -43 | floating-point result out of range |
| -4 | stack underflow | -44 | floating-point stack overflow |
| -5 | return stack overflow | -45 | floating-point stack underflow |
| -6 | return stack underflow | -46 | floating-point invalid argument |
| -7 | do-loops nested too deeply | -47 | compilation word list deleted |
| -8 | dictionary overflow | -48 | invalid POSTPONE |
| -9 | invalid memory address | -49 | search-order overflow |
| -10 | division by zero | -50 | search-order underflow |
| -11 | result out of range | -51 | compilation word list changed |
| -12 | argument type mismatch | -52 | control-flow stack overflow |
| -13 | undefined word | -53 | exception stack overflow |
| -14 | interpreting a compile-only word | -54 | floating-point underflow |
| -15 | invalid FORGET | -55 | floating-point unidentified fault |
| -16 | attempt to use zero-length string as a name | -56 | QUIT |
| -17 | pictured numeric output string overflow | -57 | exception in sending or receiving a character |
| -18 | parsed string overflow | -58 | \[IF\], \[ELSE\], or \[THEN\] exception |
| -19 | definition name too long | -59 | ALLOCATE failed |
| -20 | write to a read-only location | -60 | FREE failed |
| -21 | unsupported operation | -61 | RESIZE failed |
| -22 | control structure mismatch | -62 | CLOSE-FILE failed |
| -23 | address alignment exception | -63 | CREATE-FILE failed |
| -24 | invalid numeric argument | -64 | DELETE-FILE failed |
| -25 | return stack imbalance | -65 | FILE-POSITION failed |
| -26 | loop parameters unavailable | -66 | FILE-SIZE failed |
| -27 | invalid recursion | -67 | FILE-STATUS failed |
| -28 | user interrupt | -68 | FLUSH-FILE failed |
| -29 | compiler nesting | -69 | OPEN-FILE failed |
| -30 | obsolescent feature | -70 | READ-FILE failed |
| -31 | >BODY used on non-CREATEd definition | -71 | READ-LINE failed |
| -32 | invalid name argument | -72 | RENAME-FILE failed |
| -33 | block read exception | -73 | REPOSITION-FILE failed |
| -34 | block write exception | -74 | RESIZE-FILE failed |
| -35 | invalid block number | -75 | WRITE-FILE failed |
| -36 | invalid file position | -76 | WRITE-LINE failed |
| -37 | file I/O exception | -77 | malformed xchar |
| -38 | non-existent file | -78 | SUBSTITUTE failed |
| -39 | unexpected end of file | -79 | REPLACES failed |
| -40 | invalid BASE for floating point conversion |  |  |

### System errors

When Linux refuses something, such as opening a file or a device, the code is -512 minus the Linux error number, and the message is Linux's own:

| Code | Message |
| --- | --- |
| -513 | Operation not permitted |
| -514 | No such file or directory |
| -525 | Permission denied |
| -528 | Device or resource busy |
| -529 | File exists |
| -623 | Connection refused |
| -622 | Connection timed out |
| -625 | No route to host |

`permission denied` for a device usually means your user isn't in the device's group; see Chapter 18.

### ZeroForth's own codes

| Code | Message |
| --- | --- |
| -2048 | no such device or hardware not available |
| -2049 | I2C transfer failed |
| -2050 | no audio device |
| -2051 | image could not be loaded |
| -2052 | invalid task (for example `STOP` at the prompt) |
| -2053 | word has no source location (`LOCATE` on a built-in word) |
| -2054 | the file ended inside a definition (a missing ;?) |

## Appendix D. Answers to the Exercises

These are tested answers, but they are not the only ones. If your version gives the same results, it is right. Words from the chapter itself, such as `SQUARE` or `STARS`, are assumed to be defined.

### Chapter 1

**1.** `17 25 + .` gives 42, `100 37 - .` gives 63, `12 12 * .` gives 144, and `99 9 / .` gives 11.

**2.** `." Ada Lovelace"` prints the name. The space after `."` is needed; the one before the closing quote is not.

**3.** You get `3+ ? undefined word`. Forth splits its input only at spaces, so `3+` is a single word. It isn't in the dictionary, and it isn't a number either.

**4.** `WORDS-LIKE CIRCLE` lists `CIRCLE` and `FILL-CIRCLE`; then try, for example, `HELP FILL-CIRCLE`.

**5.** `BEEP` beeps, and `440 500 SOUND` plays a note for half a second.

### Chapter 2

**1.** `3 4 + 5 2 - * .` gives 21, and `100 6 7 * - .` gives 58.

**2.** `<3> 3 1 2`. Two `ROT`s do the same as one `-ROT`.

**3.** `SWAP OVER`.

**4.** `SWAP ROT` turns `1 2 3` into `3 2 1`.

**5.** `DUP * SWAP DUP * SWAP - .` gives -7.

**6.** `900 2 3 */ .` gives 600, and `4250 7 100 */ .` gives 297; the exact answer is 297.5, and whole-number division drops the half.

### Chapter 3

```
: TRIPLE ( n -- 3n )  3 * ;
5 TRIPLE SQUARE .  225  ok
: AREA ( w h -- area )  * ;
: PERIMETER ( w h -- p )  + 2 * ;
: KM>MILES ( km -- miles )  1000 1609 */ ;
: MILES>KM ( miles -- km )  1609 1000 */ ;
: DAYS ( n -- seconds )  24 * HOURS ;
7 DAYS .  604800  ok
: SUM-OF-SQUARES ( a b -- c )  SQUARE SWAP SQUARE + ;
3 4 SUM-OF-SQUARES .  25  ok
```

**6.** After `MARKER --try--  : AAA ;  : BBB ;  --try--`, the command `WORDS-LIKE AAA` reports `0 words`.

### Chapter 4

```
: EVEN? ( n -- flag )  2 MOD 0= ;
: MYABS ( n -- u )  DUP 0< IF NEGATE THEN ;
: TEEN? ( age -- flag )  13 20 WITHIN ;
: .GRADE ( score -- )
  DUP 90 >= IF DROP ." A" EXIT THEN
  DUP 80 >= IF DROP ." B" EXIT THEN
  DUP 70 >= IF DROP ." C" EXIT THEN
  DROP ." F" ;
: .NOTE ( n -- )
  CASE  0 OF ." C" ENDOF  1 OF ." D" ENDOF  2 OF ." E" ENDOF  3 OF ." F" ENDOF
        4 OF ." G" ENDOF  5 OF ." A" ENDOF  6 OF ." B" ENDOF  ." ?"  ENDCASE ;
```

`EVEN?` gives -1 for 4 and 0 for 7 and -3. The name `ABS` is taken, so the answer uses `MYABS`.

**6.** 0, -1 and 7. In binary, 5 OR 3 is 101 OR 011, which is 111.

### Chapter 5

```
21 2 DO I . 2 +LOOP
: STARBOX ( w h -- )  0 ?DO CR DUP STARS LOOP DROP ;
: STAIRS ( n -- )  1+ 1 ?DO CR I STARS LOOP ;
: STEPS ( n -- count )
  0 SWAP BEGIN DUP 1 > WHILE
    DUP 2 MOD IF 3 * 1+ ELSE 2/ THEN  SWAP 1+ SWAP
  REPEAT DROP ;
: SUMSQ ( n -- sum )  0 SWAP 1+ 1 ?DO I DUP * + LOOP ;
: LAUNCH ( -- )  0 10 DO I . 1000 MS -1 +LOOP ." Liftoff!" ;
```

`27 STEPS .` gives 111, and `10 SUMSQ .` gives 385.

### Chapter 6

```
VARIABLE COUNTER
: BUMP ( -- )  1 COUNTER +! ;
: .COUNTER ( -- )  COUNTER ? ;
0 VALUE CLICKS
: CLICK ( -- )  1 +TO CLICKS ;
: SWAP-VARS ( addr1 addr2 -- )  2DUP @ SWAP @ ROT ! SWAP ! ;
: DIST2 ( x1 y1 x2 y2 -- d2 )  {: x1 y1 x2 y2 :}  x2 x1 - DUP *  y2 y1 - DUP * + ;
VARIABLE BEST
: SEEN ( n -- )  BEST @ MAX BEST ! ;
VARIABLE FOUND
: COUNT-PRIMES ( n -- count )
  0 FOUND !  1+ 2 ?DO I PRIME? IF 1 FOUND +! THEN LOOP  FOUND @ ;
1000 COUNT-PRIMES .  168  ok
```

### Chapter 7

```
CREATE SQUARES  10 CELLS ALLOT
: FILL-SQUARES ( -- )  10 0 DO  I I *  I CELLS SQUARES + !  LOOP ;
: .SQUARES ( -- )  10 0 DO  I CELLS SQUARES + ?  LOOP ;
: SUM-ARRAY ( addr n -- sum )  0 -ROT  0 ?DO  DUP I CELLS + @ ROT + SWAP  LOOP DROP ;
DAYS-IN 12 SUM-ARRAY .  365  ok
: MAX-ARRAY ( addr n -- max )  OVER @ -ROT  0 ?DO  DUP I CELLS + @ ROT MAX SWAP  LOOP DROP ;
BEGIN-STRUCTURE POINT  FIELD: P.X  FIELD: P.Y  END-STRUCTURE
: .POINT ( addr -- )  ." (" DUP P.X @ 0 .R ." , " P.Y @ 0 .R ." )" ;
: ONES ( n -- n )  DUP CELLS ALLOCATE THROW {: n a :}
  n 0 ?DO 1 a I CELLS + ! LOOP  a n SUM-ARRAY  a FREE THROW ;
```

`0 .R` prints a number with no space after it, which keeps `.POINT` tidy.

### Chapter 8

```
: .CHARS ( c-addr u -- )  BOUNDS ?DO I C@ . LOOP ;
: COUNT-CHAR ( c c-addr u -- n )  {: c a u | n :}  a u BOUNDS ?DO  I C@ c = IF 1 +TO n THEN  LOOP n ;
CHAR l S" hello world" COUNT-CHAR .  3  ok
: .HM ( minutes -- )  60 /MOD 0 .R ." :" 0 <# # # #> TYPE ;
125 .HM  2:05 ok
: .DOLLARS ( cents -- )  0 <# # # [CHAR] . HOLD #S [CHAR] $ HOLD #> TYPE ;
1234 .DOLLARS  $12.34 ok
: BASES ( -- )  16 0 DO  CR I 4 .R  I HEX 4 .R  I BINARY 6 .R  DECIMAL  LOOP ;
```

**5.** It prints 16. `HEX` changes `BASE` before `10` is read, so 10 is read in hexadecimal, which is sixteen. `.` then prints it in decimal.

### Chapter 9

```
: YES? ( -- flag )
  BEGIN KEY TOLOWER DUP [CHAR] y = OVER [CHAR] n = OR 0= WHILE DROP REPEAT
  [CHAR] y = ;
: TYPING ( -- )  BEGIN KEY DUP K-ENTER <> WHILE TOUPPER EMIT REPEAT DROP ;
```

**2.** Make `HIDE-AT` print a dot instead of a space: `X @ Y @ AT-XY [CHAR] . EMIT`.

**4.** Add this line to `GUESS` after a wrong guess has been counted: `tries 7 = IF CR ." Out of guesses! It was " secret . EXIT THEN`.

**5.** Check for an early key before printing "NOW!":

```
: REACTION ( -- )
  CR ." Get ready..."  2000 RANDOM 1000 + MS
  KEY? IF  BEGIN KEY? WHILE KEY DROP REPEAT  CR ." Too soon!" EXIT  THEN
  CR ." NOW!"  TICKS  KEY DROP  TICKS SWAP -
  CR ." You took " . ." ms" ;
```

### Chapter 10

```
CREATE LINE-BUF  256 ALLOT
: COUNT-LINES ( c-addr u -- n )
  R/O OPEN-FILE THROW {: fid | n :}
  BEGIN LINE-BUF 256 fid READ-LINE THROW WHILE DROP 1 +TO n REPEAT DROP
  fid CLOSE-FILE THROW  n ;
: COPY-FILE ( c-addr1 u1 c-addr2 u2 -- )
  2SWAP SLURP-FILE 2SWAP W/O CREATE-FILE THROW {: a u fid :}
  a u fid WRITE-FILE THROW  fid CLOSE-FILE THROW  a FREE THROW ;
```

**5.** `1 BEDIT`, type a definition such as `: HI ." hello from block 1" ;`, press Ctrl+S and Esc, then `1 LOAD HI`.

### Chapter 11

```
: C>F ( F: c -- f )  9E0 F* 5E0 F/ 32E0 F+ ;
37E0 C>F F.  98.6  ok
: CIRCLE-AREA ( F: r -- area )  FDUP F* PI F* ;
: QUARTER-WAVE ( F: mhz -- metres )  71.3E0 FSWAP F/ ;
: POWERS ( -- )  11 0 DO  CR I 2 .R SPACE  2E0 I S>F F** F.  LOOP ;
: DBM>WATTS ( F: dbm -- watts )  10E0 F/ FALOG 1000E0 F/ ;
30E0 DBM>WATTS F.  1.  ok
```

`CIRCLE-AREA` is a safe name, although `CIRCLE` alone is a graphics word: names must match exactly. `14.2E0 QUARTER-WAVE 2 F.R` gives 5.02 metres.

### Chapter 12

```
: APPLY ( addr n xt -- )  {: a n xt :}  n 0 ?DO  a I CELLS + DUP @ xt EXECUTE SWAP !  LOOP ;
DEFER SPEAK
: WOOF ( -- )  ." Woof" ;
: MEOW ( -- )  ." Meow" ;
' WOOF IS SPEAK
: NOTE ( hz "name" -- )  CREATE ,  DOES> ( -- hz )  @ ;
440 NOTE A4
: COUNTDOWN ( n "name" -- )  CREATE ,  DOES> ( -- n )  DUP @  DUP 0> IF  DUP 1- ROT !  ELSE NIP THEN ;
: TRY-DIVIDE ( a b -- )  ['] / CATCH IF 2DROP ." can't divide by zero" ELSE . THEN ;
```

`APPLY` needs a word that takes one number and leaves one, such as `1+` or `[: DUP * ;]`. After `3 COUNTDOWN T`, five uses of `T` give 3 2 1 0 0.

### Chapter 13

```
: CHESS ( -- )
  8 0 DO  8 0 DO
    I J + 2 MOD IF BROWN ELSE WHITE THEN COLOR
    I 20 * J 20 * 20 20 FILL-RECT
  LOOP  LOOP ;
: BUBBLES ( -- )
  CLS  50 0 DO
    360 RANDOM 100 100 HSV COLOR
    GWIDTH RANDOM GHEIGHT RANDOM 20 RANDOM 3 + CIRCLE
  LOOP ;
: TICK-MARK ( i -- )
  30 * S>F DEG>RAD  FDUP FSIN FSWAP FCOS
  FOVER 60E0 F* F>S 160 +  FDUP 60E0 F* F>S NEGATE 85 +
  FSWAP 72E0 F* F>S 160 +  72E0 F* F>S NEGATE 85 +  LINE ;
: CLOCK-FACE ( -- )  CLS WHITE COLOR  160 85 78 CIRCLE  12 0 DO I TICK-MARK LOOP ;
: HEARTBEAT ( -- )
  GRAPHICS  BEGIN
    40 10 DO  CLS RED COLOR 160 85 I FILL-CIRCLE SHOW 15 MS  LOOP
    10 40 DO  CLS RED COLOR 160 85 I FILL-CIRCLE SHOW 15 MS  -1 +LOOP
  KEY? UNTIL KEY DROP ;
```

**4.** Keep the colour in a variable: `VARIABLE BALL-COLOR` and `: NEW-COLOR ( -- )  360 RANDOM 100 100 HSV BALL-COLOR ! ;`. Call `NEW-COLOR` next to each `NEGATE` in `STEP-BALL`, and use `BALL-COLOR @ COLOR` in `DRAW-BALL`.

### Chapter 14

```
: POLYGONS ( -- )  CLS  9 3 DO  PU I 3 - 52 * 14 + 50 SETXY 90 SETH PD  I 20 POLY  LOOP ;
: STAR-SPIRAL ( -- )  CLS  36 0 DO  I 10 * 100 100 HSV COLOR  60 STAR  10 RT  LOOP ;
: SUM-DIGITS ( n -- sum )  DUP 10 < IF EXIT THEN  10 /MOD RECURSE + ;
: KOCHS ( -- )  CLS CYAN COLOR  4 0 DO  PU I 78 * 8 + 100 SETXY 90 SETH PD  70E0 I KOCH  LOOP ;
```

A star turns through two whole circles, so the turtle ends each one where it started; that is why `STAR-SPIRAL` works. `1234 SUM-DIGITS .` gives 10.

**4.** Change `25 LT` and `25 LT` to `30 LT`, and `50 RT` to `60 RT`. At 45 degrees the branches spread out much more widely, and the tree looks like a bush.

### Chapter 15

```
262 330 392 1000 CHORD SOUND-WAIT  220 262 330 1000 CHORD
: RISING ( -- )  85 48 DO I MIDI>HZ 30 SOUND LOOP ;
: COIN ( -- )  988 80 SOUND 1319 300 SOUND ;
: .CODE ( c-addr u -- )  BOUNDS ?DO  I C@ MORSE-CODE TYPE SPACE  LOOP ;
S" HELLO" .CODE  .... . .-.. .-.. ---  ok
S" T80 L4 O4 C C G G A A G2" PLAY
```

For exercise 5, play your tune again with a different `T` at the start.

### Chapter 16

**1.** Add `FIELD: ROCK.COLOR` to the structure. In `NEW-ROCK`, add `360 RANDOM 100 100 HSV OVER ROCK.COLOR !` at the start, and in `DRAW-ROCKS` use `I ROCK# DUP ROCK.COLOR @ COLOR` before drawing each rock.

**2.** Add to `DRAW-SCORE`: `S" LEVEL " 80 4 DRAW-TEXT  LEVEL 0 <# #S #> 116 4 DRAW-TEXT`.

**3.** Replace `ESC?` in the game loop with this word:

```
: PAUSE-GAME ( -- )  BEGIN KEY [CHAR] p = UNTIL ;
: KEYS? ( -- flag )
  KEY? 0= IF FALSE EXIT THEN
  KEY DUP [CHAR] p = IF DROP PAUSE-GAME FALSE ELSE K-ESC = THEN ;
```

**4.** Add to the end of `SETUP`: `6 0 DO  CLS  I 2 MOD 0= IF DRAW-SHIP THEN  SHOW 150 MS  LOOP`.

### Chapter 17

```
TASK BEEPER
: BEEPS-ON ( -- )  BEEPER ACTIVATE  BEGIN BEEP 5000 MS AGAIN ;
: BEEPS-OFF ( -- )  BEEPER KILL ;
: YYYY-MM-DD ( -- c-addr u )
  TIME&DATE {: s m h d mo y :}
  <#  d 0 # # 2DROP  [CHAR] - HOLD  mo 0 # # 2DROP  [CHAR] - HOLD  y 0 # # # #  #> ;
TASK BLINKY
: BLINK-ON ( -- )
  BLINKY ACTIVATE  BEGIN
    RED COLOR 310 10 4 FILL-CIRCLE  250 MS
    BLACK COLOR 310 10 4 FILL-CIRCLE  250 MS
  AGAIN ;
```

**2.** Add `1 GFONT WHITE COLOR YYYY-MM-DD 80 CENTRED` to `DRAW-CLOCK`.

**4.** Each task needs its own starting word, because `ACTIVATE` ends the definition it is in. Make two, one adding to `FAST` every 100 ms and one to `SLOW` every 300 ms; after ten seconds they show about 100 and 33.

**5.** Use `100000 COUNT-PRIMES`, and replace `DONE ON` with `CR ." Found " FOUND ? ." primes"`.

### Chapter 18

```
: FLASH ( pin ms -- )  OVER HIGH MS LOW 200 MS ;
: SOS-LIGHT ( pin -- )
  DUP OUTPUT
  3 0 DO DUP 200 FLASH LOOP  3 0 DO DUP 600 FLASH LOOP  3 0 DO DUP 200 FLASH LOOP
  DROP ;
TASK WATCHER
: BATTERY-LOG ( -- )  WATCHER ACTIVATE  BEGIN CR ." Battery: " BATTERY . ." %" 60000 MS AGAIN ;
: .CPU-TEMP ( -- )  CPU-TEMP 100 / 0 <# # [CHAR] . HOLD #S #> TYPE ."  C" ;
: TILT-ALARM ( -- )  BEGIN  X-TILT FABS 30E0 F> IF BEEP THEN  200 MS  KEY? UNTIL KEY DROP ;
```

`.CPU-TEMP` turns 47312 into 473, then puts a point before the last digit.

### Chapter 19

**1.** Change the content type in `REPLY` to `text/html`, and write the report as HTML:

```
: .STATUS ( -- )
  ." <h1>" HOSTNAME TYPE ." </h1>"
  ." <p>Battery: <b>" BATTERY . ." %</b></p>" ;
```

**2.** Give `REPLY` the word to run, as `( xt fid -- )`, and choose it in `SERVE-ONE`: `S" /time" ASKED? IF ['] .TIME ELSE ['] .STATUS THEN client REPLY`.

**3.** `0 PARSE` takes the rest of the line as a string:

```
: SAY ( "text" -- )  0 PARSE S" 192.168.1.255" 4210 SOCK UDP-SEND THROW ;
```

**4.** `S" uptime -p" SHELL-LINE`.

**5.** Add `BEEP` after `TYPE` inside `LISTEN`.

### Chapter 20

```
: DX ( "grid" -- )
  MY-GRID PARSE-NAME 2OVER 2OVER GRID-DISTANCE KM>MILES
  CR 0 F.R ." miles, heading " GRID-BEARING 0 F.R ." degrees" ;
DX IO91wm
3365 miles, heading 52 degrees ok
: CQ ( -- )  S" CQ CQ CQ DE W1AW W1AW K" KEY-TEXT ;
: BAND@ ( -- )  RIG-FREQ@ 1000 / .BAND ;
: QSOS ( -- n )  S" log.csv" COUNT-LINES ;
```

**2.** In `QUIZ`, replace `26 RANDOM [CHAR] A +` with `36 RANDOM DUP 26 < IF [CHAR] A + ELSE 26 - [CHAR] 0 + THEN`.

**5.** In `QSO`, add `RIG-FREQ@ 0 <# #S #> fid FIELD,` just before the first `PARSE-NAME`.

### Chapter 21

**1.** `n 0 DO` counts up from 0, and with `-1 +LOOP` it never reaches n, so it runs on and on. Use `0 SWAP DO I . -1 +LOOP`.

**2.** `UPPER` uses up the string, leaving nothing for `TYPE`. Use `2DUP UPPER TYPE`.

**3.** The `LOOP` is missing, so `;` reports `control structure mismatch`.

**4.** `AVERAGE` prints its answer instead of leaving it, so `10 *` finds no number to multiply. Remove the `.`: `: AVERAGE ( a b -- avg )  + 2 / ;`.

**5.** The squares are left on the stack, not printed; it needs `I DUP * .`. Use `?DO` too, so that `0 SQUARES` does nothing.

### Chapter 22

**1.** The second cell, which holds `0A 00 00 00 00 00 00 00`: 10 in hexadecimal. The first cell is the word that pushes it, and the third is `EXIT`.

**2.** `: 3DROP ( a b c -- )  2DROP DROP ;` needs no return stack at all. `: ROT3 ( a b c -- b c a )  >R SWAP R> SWAP ;` does.

**3.** `: TIMES ( n xt -- )  SWAP 0 ?DO  DUP >R EXECUTE R>  LOOP DROP ;` keeps the xt safe while the word runs, so the word can use the stack freely. `3 [: ." hi " ;] TIMES` prints hi three times.

**4.** `CONSTANT` is built in C, while `ACCEPT` and `MS` are written in Forth, in `kernel.fs`.
