\ bounce.fs -- a ball bouncing around the screen.
\ INCLUDE examples/bounce.fs     any key stops it.
\ The smallest animation: draw a frame, SHOW it, move, repeat.
160 VALUE X   85 VALUE Y   3 VALUE DX   2 VALUE DY

: MOVE-BALL ( -- )
  X DX + TO X   Y DY + TO Y
  X 8 < X 311 > OR IF DX NEGATE TO DX THEN
  Y 8 < Y 161 > OR IF DY NEGATE TO DY THEN ;

: BOUNCE ( -- )
  GRAPHICS  BLACK PAPER
  BEGIN
    CLS  GOLD COLOR  X Y 8 FILL-CIRCLE  SHOW
    MOVE-BALL  20 MS
  KEY? UNTIL KEY DROP ;

BOUNCE
