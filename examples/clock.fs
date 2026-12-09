\ clock.fs -- an analogue clock that keeps ticking while you work.
\ INCLUDE examples/clock.fs
\ The clock runs as a background task: the prompt stays usable below it.
\ CLOCK-OFF stops it, CLOCK-ON starts it again.
\
\ Shows: TASK and ACTIVATE, floating-point trigonometry and TIME&DATE.

160 CONSTANT CX     58 CONSTANT CY     54 CONSTANT RADIUS

\ The point at angle a (degrees clockwise from 12 o'clock) and length r.
: POLAR ( a r -- x y )
  S>F  S>F DEG>RAD FSINCOS             ( F: r sin cos )
  FROT FTUCK F* F>S NEGATE CY +        ( F: sin r ) ( y )
  >R F* F>S CX + R> ;

: HAND ( a r width rgb -- )
  COLOR >R  CX CY 2SWAP POLAR          ( cx cy x y )
  R> 1 > IF 2OVER 2OVER LINE  2SWAP 1+ 2SWAP 1+ LINE ELSE LINE THEN ;

: FACE ( -- )
  NAVY COLOR CX CY RADIUS FILL-CIRCLE
  SKY COLOR CX CY RADIUS CIRCLE
  60 0 DO
    I 6 * RADIUS 4 -  POLAR
    I 5 MOD IF WHITE COLOR PLOT ELSE GOLD COLOR 2 2 FILL-RECT THEN
  LOOP ;

\ Pictured output builds the string from the right: seconds first.
: TIME-STRING ( sec min hour -- c-addr u )
  <# ROT 0 # # 2DROP [CHAR] : HOLD SWAP 0 # # 2DROP [CHAR] : HOLD 0 # # #> ;

: DRAW ( -- )
  TIME&DATE DROP DROP DROP              ( sec min hour )
  BLACK COLOR 0 0 GWIDTH 120 FILL-RECT
  FACE
  2 PICK 6 *  RADIUS 6 -  1 RED  HAND                     \ seconds
  OVER 6 * 3 PICK 10 / +  RADIUS 10 -  2 WHITE HAND      \ minutes
  DUP 12 MOD 30 * 2 PICK 2/ +  RADIUS 2/  2 GOLD HAND    \ hours
  GOLD COLOR CX CY 3 FILL-CIRCLE
  TIME-STRING  WHITE COLOR  2DUP TEXT-WIDTH GWIDTH SWAP - 4 -  4 DRAW-TEXT ;

TASK CLOCK-TASK
: CLOCK-ON ( -- )
  4 SPLIT BLACK PAPER CLS
  CLOCK-TASK ACTIVATE
  BEGIN DRAW 1000 MS AGAIN ;
: CLOCK-OFF ( -- )  CLOCK-TASK KILL ;

CLOCK-ON
.( The clock is running. Try  2 3 + .  while it ticks; CLOCK-OFF stops it.) CR
