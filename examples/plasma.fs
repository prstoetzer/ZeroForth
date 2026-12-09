\ plasma.fs -- an animated colour plasma, the classic demo effect.
\ INCLUDE examples/plasma.fs     any key stops it.
\
\ Shows: lookup tables built with CREATE and ALLOT, a colour palette made
\ with HSV, and flicker-free animation with SHOW.

\ A table of 256 sine values from -127 to 127, built once with floats.
CREATE SINES 256 CELLS ALLOT
: MAKE-SINES ( -- )
  256 0 DO  I S>F 256E0 F/ 2E0 F* PI F* FSIN 127E0 F* F>S  SINES I CELLS + !  LOOP ;
: SIN@ ( n -- -127..127 )  255 AND CELLS SINES + @ ;

\ 256 colours around the colour wheel.
CREATE PALETTE 256 CELLS ALLOT
: MAKE-PALETTE ( -- )
  256 0 DO  I 360 256 */  90 100 HSV  PALETTE I CELLS + !  LOOP ;
: PAL@ ( n -- rgb )  255 AND CELLS PALETTE + @ ;

4 VALUE CELL-SIZE        \ draw blocks of 4x4 pixels: try 2 for finer detail
0 VALUE T                \ time, one step per frame

\ The plasma value at grid position x y: four sine waves added up.
: PLASMA@ ( x y -- n )
  OVER 9 * T + SIN@
  OVER 7 * T 2* - SIN@ +
  >R 2DUP + 5 * T 3 * + SIN@ R> +
  -ROT SWAP 2* SWAP 3 * + T - SIN@ + ;

: FRAME ( -- )
  GHEIGHT CELL-SIZE / 1+ 0 DO
    GWIDTH CELL-SIZE / 0 DO
      I J PLASMA@ 2/ T + PAL@ COLOR
      I CELL-SIZE *  J CELL-SIZE *  CELL-SIZE DUP FILL-RECT
    LOOP
  LOOP
  SHOW ;

: PLASMA ( -- )
  MAKE-SINES MAKE-PALETTE
  GRAPHICS CLS
  BEGIN  FRAME  T 2 + TO T  KEY? UNTIL
  KEY DROP ;

PLASMA
.( Type PLASMA to run it again; 2 TO CELL-SIZE for finer blocks.) CR
