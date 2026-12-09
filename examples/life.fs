\ life.fs -- John Conway's Game of Life.
\ INCLUDE examples/life.fs
\ Keys: R new random world, G a glider gun, space pause, any other key stops.
\
\ Every cell lives or dies by counting its eight neighbours: a live cell with
\ two or three live neighbours survives, an empty cell with exactly three
\ becomes alive. The world wraps around at the edges.

80 CONSTANT W   42 CONSTANT H   4 CONSTANT PX      \ 80x42 cells of 4x4 pixels
CREATE WORLD W H * ALLOT
CREATE NEXT-WORLD W H * ALLOT

: SPOT ( x y -- addr )  H MOD H + H MOD W *  SWAP W MOD W + W MOD +  WORLD + ;
: ALIVE? ( x y -- 0|1 )  SPOT C@ ;

: NEIGHBOURS ( x y -- n )
  {: x y | n :}
  2 -1 DO  2 -1 DO
    I J OR IF  x I +  y J +  ALIVE?  n + TO n  THEN
  LOOP LOOP  n ;

: RULE ( alive n -- 0|1 )  SWAP IF 2 4 WITHIN ELSE 3 = THEN 1 AND ;

: GENERATION ( -- )
  H 0 DO W 0 DO
    I J ALIVE?  I J NEIGHBOURS  RULE  NEXT-WORLD J W * I + + C!
  LOOP LOOP
  NEXT-WORLD WORLD W H * MOVE ;

: DRAW ( -- )
  CLS  LIME COLOR
  H 0 DO W 0 DO
    I J ALIVE? IF I PX * J PX * PX 1- DUP FILL-RECT THEN
  LOOP LOOP
  SHOW ;

: RANDOM-WORLD ( -- )  W H * 0 DO 4 RANDOM 0= 1 AND WORLD I + C! LOOP ;

\ Gosper's glider gun, row by row: O marks a live cell.
: ROW ( c-addr u y -- )
  -ROT 0 DO  DUP I + C@ [CHAR] O = IF OVER I 2 + SWAP 2 + SPOT 1 SWAP C! THEN  LOOP 2DROP ;
: GLIDER-GUN ( -- )
  WORLD W H * ERASE
  S" ........................O" 0 ROW
  S" ......................O.O" 1 ROW
  S" ............OO......OO............OO" 2 ROW
  S" ...........O...O....OO............OO" 3 ROW
  S" OO........O.....O...OO" 4 ROW
  S" OO........O...O.OO....O.O" 5 ROW
  S" ..........O.....O.......O" 6 ROW
  S" ...........O...O" 7 ROW
  S" ............OO" 8 ROW ;

: LIFE ( -- )
  GRAPHICS DARK-GRAY PAPER RANDOM-WORLD
  BEGIN
    DRAW GENERATION
    KEY? IF
      KEY CASE
        [CHAR] r OF RANDOM-WORLD FALSE ENDOF
        [CHAR] g OF GLIDER-GUN FALSE ENDOF
        BL OF KEY DROP FALSE ENDOF
        TRUE SWAP
      ENDCASE
    ELSE FALSE THEN
  UNTIL
  BLACK PAPER ;

LIFE
.( Type LIFE to play again.) CR
