\ level.fs -- a spirit level using the motion sensor.
\ INCLUDE examples/level.fs     any key stops it.
\
\ ACCEL gives the acceleration on three axes in m/s2. Lying flat, gravity
\ pulls straight along the z axis; tilting moves some of it into x and y.
\ If the bubble moves the wrong way, change the signs in BUBBLE.

FVARIABLE AX   FVARIABLE AY   FVARIABLE AZ
: READ-ACCEL ( -- )  ACCEL AZ F! AY F! AX F! ;

\ How far from level, in degrees.
: TILT ( F: -- degrees )
  AX F@ FSQUARE AY F@ FSQUARE F+ FSQRT  AZ F@ FABS  FATAN2 RAD>DEG ;

: DIAL ( -- )
  DARK-GRAY COLOR 160 85 62 FILL-CIRCLE
  GRAY COLOR 160 85 62 CIRCLE  160 85 16 CIRCLE
  98 85 222 85 LINE  160 23 160 147 LINE ;

: BUBBLE ( -- )
  AX F@ 9E0 F* F>S 160 + 110 MAX 210 MIN
  AY F@ 9E0 F* F>S NEGATE 85 + 35 MAX 135 MIN
  2DUP LIME COLOR 12 FILL-CIRCLE  WHITE COLOR 12 CIRCLE ;

\ Tenths of a degree as text: 123 gives "12.3".
: TENTHS ( n -- c-addr u )  0 <# # [CHAR] . HOLD #S #> ;

: LEVEL ( -- )
  IMU? 0= IF ." No motion sensor was found." CR EXIT THEN
  GRAPHICS BLACK PAPER
  BEGIN
    READ-ACCEL  CLS DIAL BUBBLE
    TILT FDUP 10E0 F* F>S
    1E0 F< IF GREEN ELSE WHITE THEN COLOR
    S" Tilt" 4 4 DRAW-TEXT  TENTHS 4 18 DRAW-TEXT  S" deg" 4 32 DRAW-TEXT
    SHOW 50 MS
  KEY? UNTIL KEY DROP ;

LEVEL
