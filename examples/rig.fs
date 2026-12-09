\ rig.fs -- a big frequency display and tuning knob for your radio.
\ INCLUDE examples/rig.fs, then choose a connection and start the panel:
\   S" localhost" 4532 USE-RIGCTLD RIG-PANEL       Hamlib's rigctld
\   $94 S" /dev/ttyUSB0" 19200 USE-CIV RIG-PANEL   an Icom radio by CI-V
\   USE-DEMO RIG-PANEL                             no radio: just practise
\ Keys: Left and Right (fn+Z, fn+C) or A and D tune; Up and Down (fn+F,
\ fn+X) or W and S change the step; Esc leaves.
\
\ Shows: libraries loaded with REQUIRE, DEFER to choose the radio's
\ interface at run time, quotations, and big text on the canvas.

REQUIRE rigctl.fs
REQUIRE civ.fs

DEFER RADIO-FREQ@ ( -- hz )
DEFER RADIO-FREQ! ( hz -- )
DEFER RADIO-MODE ( -- c-addr u )

: USE-RIGCTLD ( c-addr u port -- )
  RIG-OPEN
  ['] RIG-FREQ@ IS RADIO-FREQ@  ['] RIG-FREQ! IS RADIO-FREQ!  ['] RIG-MODE@ IS RADIO-MODE ;

: USE-CIV ( radio-addr c-addr u baud -- )
  CIV-OPEN TO CIV-RADIO
  ['] CIV-FREQ@ IS RADIO-FREQ@  ['] CIV-FREQ! IS RADIO-FREQ!
  [: CIV-MODE@ CIV-MODE-NAME ;] IS RADIO-MODE ;

14074000 VALUE DEMO-HZ
: USE-DEMO ( -- )
  [: DEMO-HZ ;] IS RADIO-FREQ@  [: TO DEMO-HZ ;] IS RADIO-FREQ!  [: S" USB" ;] IS RADIO-MODE ;
USE-DEMO

0 VALUE HZ                                  \ the frequency on show
CREATE STEPS  10 , 100 , 1000 , 10000 , 100000 , 1000000 ,
2 VALUE STEP#                               \ 1 kHz
: STEP ( -- hz )  STEPS STEP# CELLS + @ ;
CREATE MODE-NAME 16 ALLOT   0 VALUE MODE-LEN

: FREQ$ ( hz -- c-addr u )
  0 <# # # # [CHAR] . HOLD # # # [CHAR] . HOLD #S #> ;

: STEP$ ( -- c-addr u )
  STEP# CASE
    0 OF S" 10 Hz" ENDOF  1 OF S" 100 Hz" ENDOF  2 OF S" 1 kHz" ENDOF
    3 OF S" 10 kHz" ENDOF 4 OF S" 100 kHz" ENDOF S" 1 MHz" ROT
  ENDCASE ;

24 CONSTANT CW      48 CONSTANT CH      50 CONSTANT FY   \ big digits

: CENTRE ( c-addr u y -- )  >R 2DUP TEXT-WIDTH GWIDTH SWAP - 2/ R> DRAW-TEXT ;

: DRAW-PANEL ( -- )
  BLACK PAPER CLS
  NAVY COLOR 0 0 GWIDTH 16 FILL-RECT
  1 GFONT 1 TEXT-SCALE
  WHITE COLOR MODE-NAME MODE-LEN 4 2 DRAW-TEXT
  SKY COLOR S" ZeroForth rig control" 2DUP TEXT-WIDTH GWIDTH SWAP - 4 - 2 DRAW-TEXT
  2 GFONT 3 TEXT-SCALE  GOLD COLOR
  HZ FREQ$ DUP >R FY CENTRE
  \ Underline the digit that the step changes.
  GWIDTH R@ CW * - 2/                     ( x of the first character )
  STEP# 1+ DUP 3 / +                      ( its place from the right )
  R> SWAP - 1- CW * +  FY CH + 2 +  CW 3 FILL-RECT
  1 GFONT 1 TEXT-SCALE  LIGHT-GRAY COLOR
  S" Step " PAD SWAP MOVE  STEP$ PAD 5 + SWAP DUP >R MOVE  PAD R> 5 + 122 CENTRE
  GRAY COLOR S" Left/Right tune   Up/Down step   Esc quit" 150 CENTRE
  SHOW ;

: TUNE ( n -- )  STEP * HZ + 0 MAX  DUP TO HZ  RADIO-FREQ! ;

: KEYS? ( -- flag )        \ true when it is time to leave
  BEGIN EKEY? WHILE
    EKEY CASE
      K-LEFT OF -1 TUNE ENDOF    [CHAR] a OF -1 TUNE ENDOF
      K-RIGHT OF 1 TUNE ENDOF    [CHAR] d OF 1 TUNE ENDOF
      K-UP OF STEP# 1+ 5 MIN TO STEP# ENDOF
      [CHAR] w OF STEP# 1+ 5 MIN TO STEP# ENDOF
      K-DOWN OF STEP# 1- 0 MAX TO STEP# ENDOF
      [CHAR] s OF STEP# 1- 0 MAX TO STEP# ENDOF
      K-ESC OF TRUE EXIT ENDOF
    ENDCASE
    DRAW-PANEL
  REPEAT FALSE ;

: POLL ( -- )
  RADIO-FREQ@ TO HZ
  RADIO-MODE 15 MIN DUP TO MODE-LEN MODE-NAME SWAP MOVE ;

: RIG-PANEL ( -- )
  GRAPHICS FALSE
  BEGIN
    POLL DRAW-PANEL
    10 0 DO KEYS? IF DROP TRUE LEAVE THEN 25 MS LOOP
  DUP UNTIL DROP
  1 GFONT 1 TEXT-SCALE ;

.( Try:  USE-DEMO RIG-PANEL  or see the top of examples/rig.fs for a real radio.) CR
