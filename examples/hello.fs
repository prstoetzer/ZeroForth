\ hello.fs -- a first look at Forth on the CardputerZero.
\ Load it with:  INCLUDE examples/hello.fs
\ Then edit it with:  EDIT examples/hello.fs  (Ctrl+R runs your changes)

\ A word is defined with a colon, its name, its body and a semicolon.
\ The comment in parentheses is the stack effect: what it takes and leaves.
: GREET ( -- )
  ." Hello from ZeroForth!" CR ;

\ Words take their inputs from the stack.
: SQUARE ( n -- n*n )  DUP * ;
: CUBE ( n -- n*n*n )  DUP SQUARE * ;

\ A counted loop: I is the loop index.
: TABLE ( -- )
  CR ."  n  n^2  n^3" CR
  11 1 DO
    I 2 .R  I SQUARE 5 .R  I CUBE 5 .R CR
  LOOP ;

\ Conditions: IF ... ELSE ... THEN.
: EVEN? ( n -- flag )  2 MOD 0= ;
: DESCRIBE ( n -- )
  DUP . DUP EVEN? IF ." is even" ELSE ." is odd" THEN
  DUP 0< IF ."  and negative" THEN DROP CR ;

\ Colour on the text screen: FG takes $RRGGBB or a colour name.
: RAINBOW ( -- )
  RED FG ." R" ORANGE FG ." A" YELLOW FG ." I" GREEN FG ." N"
  CYAN FG ." B" BLUE FG ." O" PURPLE FG ." W" NORMAL CR ;

\ A variable and a value.
VARIABLE COUNTER
: BUMP ( -- )  1 COUNTER +!  ." Counter is now " COUNTER @ . CR ;

GREET
TABLE
7 DESCRIBE  -12 DESCRIBE
RAINBOW
BUMP BUMP
CR .( Try: 5 CUBE .   SEE TABLE   HELP DO) CR
