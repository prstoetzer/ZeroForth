\ turtle.fs -- turtle graphics and fractals.
\ INCLUDE examples/turtle.fs     a key moves on to the next picture.
\
\ The turtle starts in the middle facing up. FD moves it forward, RT and LT
\ turn it, PU and PD lift and lower its pen. Recursion makes fractals.

: WAIT ( -- )  S" Press a key" TOAST KEY DROP ;

\ A square spiral: each side a little longer, each turn a little more.
: SPIRAL ( -- )
  GRAPHICS CLS
  100 0 DO  I 360 100 */ 100 100 HSV COLOR  I 3 2 */ FD 91 RT  LOOP ;

\ The Koch curve: replace each line with four lines a third as long.
: KOCH ( F: len -- ) ( depth -- )
  DUP 0= IF DROP FFORWARD EXIT THEN
  1- 3E0 F/
  FDUP DUP RECURSE  60E0 FLEFT
  FDUP DUP RECURSE  120E0 FRIGHT
  FDUP DUP RECURSE  60E0 FLEFT
  RECURSE ;

: SNOWFLAKE ( -- )
  GRAPHICS CLS  CYAN COLOR
  PU  95 45 SETXY  90 SETH  PD
  3 0 DO  130E0 4 KOCH  120E0 FRIGHT  LOOP ;

\ A tree: a trunk, then two smaller trees at angles.
: TREE ( len -- )
  DUP 4 < IF DROP EXIT THEN
  DUP 12 < IF LIME ELSE BROWN THEN COLOR
  DUP FD
  25 LT  DUP 3 4 */ RECURSE
  50 RT  DUP 3 4 */ RECURSE
  25 LT
  PU DUP BK PD
  DROP ;

: PLANT ( x len -- )  PU SWAP 168 SETXY 0 SETH PD  TREE ;
: FOREST ( -- )
  GRAPHICS CLS  60 22 PLANT  160 40 PLANT  262 28 PLANT ;

\ Rotating squares in rainbow colours.
: SQUARE ( n -- )  4 0 DO DUP FD 90 RT LOOP DROP ;
: FLOWER ( -- )
  GRAPHICS CLS HOME
  36 0 DO  I 10 * 100 100 HSV COLOR  60 SQUARE  10 RT  LOOP ;

: TURTLE-DEMO ( -- )
  SPIRAL WAIT  SNOWFLAKE WAIT  FOREST WAIT  FLOWER WAIT ;

TURTLE-DEMO
.( Try: CLS 6 0 DO 80 FD 60 RT LOOP   or   CLS 160 36 PLANT) CR
