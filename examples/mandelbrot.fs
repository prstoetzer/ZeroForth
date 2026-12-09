\ mandelbrot.fs -- the Mandelbrot set, drawn with whole-number arithmetic.
\ INCLUDE examples/mandelbrot.fs     any key stops the drawing early.
\
\ Numbers are "fixed point": ONE stands for 1.0, so ONE 2/ is 0.5. Integer
\ maths is fast and exact, and */ keeps the products from overflowing.

1 20 LSHIFT CONSTANT ONE          \ 1.0 = 1048576
64 VALUE MAX-ITER

\ How many steps before the point c = cr + ci*i escapes?
: ITERATE ( cr ci -- n )
  {: cr ci | zr zi :}
  MAX-ITER 0 DO
    zr DUP ONE */  zi DUP ONE */          ( zr^2 zi^2 )
    2DUP + [ 4 ONE * ] LITERAL > IF 2DROP I UNLOOP EXIT THEN
    zr zi ONE */ 2* ci + TO zi
    - cr + TO zr
  LOOP MAX-ITER ;

\ Points inside the set are black; outside, the colour depends on the count.
: SHADE ( n -- rgb )
  DUP MAX-ITER = IF DROP BLACK EXIT THEN
  9 * 200 + 360 MOD  85 100 HSV ;

\ The part of the plane to show: top-left corner and the size of a pixel.
0 VALUE X0   0 VALUE Y0   0 VALUE STEP

\ Choose the view from its centre and width, using floating point.
: REGION ( F: x y width -- )
  GWIDTH S>F F/                                  ( F: x y pixel )
  FDUP ONE S>F F* F>S TO STEP
  FROT FOVER GWIDTH 2/ S>F F* F-  ONE S>F F* F>S TO X0
  GHEIGHT 2/ S>F F* F-  ONE S>F F* F>S TO Y0 ;

: MANDELBROT ( -- )
  GRAPHICS BLACK PAPER CLS
  GHEIGHT 0 DO
    GWIDTH 0 DO
      I STEP * X0 +  J STEP * Y0 +  ITERATE SHADE  I J PIXEL!
    LOOP
    KEY? IF LEAVE THEN
  LOOP
  KEY? IF KEY DROP THEN
  S" Mandelbrot: press a key" TOAST KEY DROP ;

\ The whole set, then a closer look at "seahorse valley".
: WHOLE ( -- )  64 TO MAX-ITER  -0.75E0 0E0 3.9E0 REGION  MANDELBROT ;
: SEAHORSE ( -- )  200 TO MAX-ITER  -0.7453E0 0.1127E0 0.012E0 REGION  MANDELBROT ;

WHOLE
.( Try SEAHORSE for a closer look, or make your own:) CR
.(   -1.25E0 0.02E0 0.2E0 REGION MANDELBROT) CR
