\ starfield.fs -- flying through space.
\ INCLUDE examples/starfield.fs
\ Keys: Up and Down (fn+F, fn+X) or W and S change the speed; any other
\ key stops.
\
\ Shows: arrays of structures, perspective with */, and SHOW animation.

200 CONSTANT #STARS
BEGIN-STRUCTURE /STAR
  FIELD: STAR.X   FIELD: STAR.Y   FIELD: STAR.Z
END-STRUCTURE

CREATE STARS #STARS /STAR * ALLOT
: STAR ( n -- addr )  /STAR * STARS + ;

4 VALUE SPEED
: NEW-STAR ( addr -- )
  1000 RANDOM 500 - OVER STAR.X !
  600 RANDOM 300 - OVER STAR.Y !
  400 RANDOM 100 + SWAP STAR.Z ! ;

: SPREAD ( -- )  #STARS 0 DO I STAR NEW-STAR LOOP ;

: ON-SCREEN? ( x y -- flag )  0 GHEIGHT WITHIN SWAP 0 GWIDTH WITHIN AND ;

\ Stars further away (bigger z) look closer to the centre: x*128/z.
\ Near stars are brighter and bigger.
: BRIGHTNESS ( z -- rgb )  500 SWAP - 255 500 */ 0 MAX 255 MIN DUP DUP RGB ;

: DRAW-STAR ( addr -- )
  DUP STAR.Z @ >R
  DUP STAR.X @ 128 R@ */ 160 +
  OVER STAR.Y @ 128 R@ */ 85 +          ( addr x y )
  2DUP ON-SCREEN? 0= IF 2DROP NEW-STAR RDROP EXIT THEN
  R@ BRIGHTNESS COLOR
  R> 150 < IF 2 2 FILL-RECT ELSE PLOT THEN
  DROP ;

: MOVE-STAR ( addr -- )
  DUP STAR.Z @ SPEED - DUP 1 < IF DROP NEW-STAR ELSE SWAP STAR.Z ! THEN ;

: STEER ( -- flag )   \ true to stop
  EKEY? 0= IF FALSE EXIT THEN
  EKEY CASE
    K-UP OF SPEED 1+ 20 MIN TO SPEED FALSE ENDOF
    [CHAR] w OF SPEED 1+ 20 MIN TO SPEED FALSE ENDOF
    K-DOWN OF SPEED 1- 1 MAX TO SPEED FALSE ENDOF
    [CHAR] s OF SPEED 1- 1 MAX TO SPEED FALSE ENDOF
    TRUE SWAP
  ENDCASE ;

: STARFIELD ( -- )
  SPREAD GRAPHICS BLACK PAPER
  BEGIN
    CLS
    #STARS 0 DO I STAR DUP DRAW-STAR MOVE-STAR LOOP
    SHOW 15 MS
  STEER UNTIL ;

STARFIELD
.( Type STARFIELD to fly again.) CR
