\ dodge.fs -- dodge the falling rocks
\ INCLUDE examples/dodge.fs, then DODGE. Hold a or d (or the arrows) to
\ steer; Esc stops. The best score is kept in dodge.hi.
[DEFINED] --dodge-- [IF] --dodge-- [THEN]
MARKER --dodge--

\ ---- the ship
VARIABLE SHIP-X
GHEIGHT 16 - CONSTANT SHIP-Y
: DRAW-SHIP ( -- )
  CYAN COLOR
  SHIP-X @ 10 -  SHIP-Y 12 +   SHIP-X @  SHIP-Y   SHIP-X @ 10 +  SHIP-Y 12 +
  FILL-TRIANGLE ;
: LEFT? ( -- flag )  'a' KEY-DOWN?  K-LEFT KEY-DOWN?  OR ;
: RIGHT? ( -- flag )  'd' KEY-DOWN?  K-RIGHT KEY-DOWN?  OR ;
: MOVE-SHIP ( -- )
  LEFT? IF -4 SHIP-X +! THEN
  RIGHT? IF 4 SHIP-X +! THEN
  SHIP-X @ 10 MAX  GWIDTH 11 - MIN  SHIP-X ! ;

\ ---- the rocks
BEGIN-STRUCTURE ROCK
  FIELD: ROCK.X
  FIELD: ROCK.Y
  FIELD: ROCK.SPEED
END-STRUCTURE
10 CONSTANT #ROCKS
CREATE ROCKS  #ROCKS ROCK * ALLOT
: ROCK# ( i -- addr )  ROCK * ROCKS + ;
VARIABLE SCORE
: LEVEL ( -- n )  SCORE @ 20 / 3 MIN ;
: NEW-ROCK ( addr -- )
  GWIDTH 12 - RANDOM 6 +  OVER ROCK.X !
  -8  OVER ROCK.Y !
  3 RANDOM 1+ LEVEL +  SWAP ROCK.SPEED ! ;
: START-ROCKS ( -- )
  #ROCKS 0 DO  I ROCK# DUP NEW-ROCK  GHEIGHT RANDOM NEGATE SWAP ROCK.Y !  LOOP ;
: MOVE-ROCKS ( -- )
  #ROCKS 0 DO
    I ROCK#  DUP ROCK.SPEED @ OVER ROCK.Y +!
    DUP ROCK.Y @ GHEIGHT 8 + > IF  1 SCORE +!  NEW-ROCK  ELSE DROP THEN
  LOOP ;
: DRAW-ROCKS ( -- )
  ORANGE COLOR
  #ROCKS 0 DO  I ROCK# DUP ROCK.X @ SWAP ROCK.Y @ 6 FILL-CIRCLE  LOOP ;

\ ---- collisions and score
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

\ ---- the high score, kept in a file
: SAVE-HIGH ( n -- )
  S" dodge.hi" W/O CREATE-FILE THROW {: n fid :}
  n 0 <# #S #> fid WRITE-LINE THROW  fid CLOSE-FILE THROW ;
: LOAD-HIGH ( -- n )
  S" dodge.hi" R/O OPEN-FILE IF DROP 0 EXIT THEN {: fid :}
  PAD 20 fid READ-LINE THROW DROP
  PAD SWAP S>NUMBER? NIP 0= IF DROP 0 THEN
  fid CLOSE-FILE THROW ;

\ ---- the game
: ESC? ( -- flag )  KEY? IF KEY K-ESC = ELSE FALSE THEN ;
: FRAME ( -- )  CLS DRAW-ROCKS DRAW-SHIP DRAW-SCORE SHOW ;
: SETUP ( -- )
  GRAPHICS  NAVY PAPER
  GWIDTH 2/ SHIP-X !  0 SCORE !  START-ROCKS ;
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
: (DODGE) ( -- )
  SETUP
  BEGIN
    MOVE-SHIP MOVE-ROCKS FRAME  20 MS
    HIT? IF GAME-OVER EXIT THEN
  ESC? UNTIL ;
: DODGE ( -- )
  ['] (DODGE) CATCH  SILENCE
  DUP -28 = IF DROP 0 THEN  THROW ;
