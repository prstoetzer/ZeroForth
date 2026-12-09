\ SPDX-License-Identifier: MIT
\ ZeroForth kernel.  Compiled at start-up by the C bootstrap compiler until
\ INTERPRET is installed, then by INTERPRET itself.  Before that point only
\ decimal or $hex numbers and single-line comments may be used.

\ ---------------------------------------------------------------- control flow
: AHEAD   POSTPONE (BRANCH) HERE 0 , ; IMMEDIATE COMPILE-ONLY
: IF      POSTPONE (?BRANCH) HERE 0 , ; IMMEDIATE COMPILE-ONLY
: THEN    HERE SWAP ! ; IMMEDIATE COMPILE-ONLY
: ELSE    POSTPONE AHEAD SWAP POSTPONE THEN ; IMMEDIATE COMPILE-ONLY
: BEGIN   HERE ; IMMEDIATE COMPILE-ONLY
: AGAIN   POSTPONE (BRANCH) , ; IMMEDIATE COMPILE-ONLY
: UNTIL   POSTPONE (?BRANCH) , ; IMMEDIATE COMPILE-ONLY
: WHILE   POSTPONE IF SWAP ; IMMEDIATE COMPILE-ONLY
: REPEAT  POSTPONE AGAIN POSTPONE THEN ; IMMEDIATE COMPILE-ONLY
: DO      POSTPONE (DO) HERE 0 , HERE ; IMMEDIATE COMPILE-ONLY
: ?DO     POSTPONE (?DO) HERE 0 , HERE ; IMMEDIATE COMPILE-ONLY
: LOOP    POSTPONE (LOOP) , HERE SWAP ! ; IMMEDIATE COMPILE-ONLY
: +LOOP   POSTPONE (+LOOP) , HERE SWAP ! ; IMMEDIATE COMPILE-ONLY
: CASE    0 ; IMMEDIATE COMPILE-ONLY
: OF      1+ >R POSTPONE OVER POSTPONE = POSTPONE IF POSTPONE DROP R> ; IMMEDIATE COMPILE-ONLY
: ENDOF   >R POSTPONE ELSE R> ; IMMEDIATE COMPILE-ONLY
: ENDCASE POSTPONE DROP 0 ?DO POSTPONE THEN LOOP ; IMMEDIATE COMPILE-ONLY
: CS-PICK ( i*x u -- i*x x ) PICK ;
: CS-ROLL ( i*x u -- i*x ) ROLL ;
: ?EXIT ( flag -- ) POSTPONE IF POSTPONE EXIT POSTPONE THEN ; IMMEDIATE COMPILE-ONLY

\ ---------------------------------------------------------------- exceptions
DEFER (UNCAUGHT-HOOK)
' (BOOT-FATAL) IS (UNCAUGHT-HOOK)

: CATCH ( i*x xt -- j*x 0 | i*x n )
  SP@ >R  FP@ >R  LP@ >R  (SOURCE-DEPTH) >R  HANDLER @ >R
  RP@ HANDLER !
  EXECUTE
  R> HANDLER !  RDROP RDROP RDROP RDROP  0 ;

: THROW ( k*x n -- k*x | i*x n )
  ?DUP IF
    (NOTE-THROW)
    HANDLER @ 0= IF (UNCAUGHT-HOOK) THEN
    HANDLER @ RP!
    R> HANDLER !
    R> (SOURCE-RESTORE)
    R> LP!
    R> FP!
    R> SWAP >R SP! DROP R>
  THEN ;
' THROW (SET-THROW)

: ABORT ( i*x -- ) ( R: j*x -- ) -1 THROW ;

\ ---------------------------------------------------------------- the interpreter
: INTERPRET ( -- )  BEGIN (INTERPRET-STEP) ?DUP WHILE EXECUTE ?STACK REPEAT ;
' INTERPRET (SET-INTERPRET)

\ From here on the kernel is compiled by INTERPRET: all number formats work.

: EVALUATE ( i*x c-addr u -- j*x )  (PUSH-SOURCE) (EVAL-SOURCE) INTERPRET (POP-SOURCE) ;
\ A file that ends in the middle of a definition (a forgotten ;) is an error.
: (INCLUDE-LOOP) ( -- )  BEGIN REFILL WHILE INTERPRET REPEAT  STATE @ IF -2054 THROW THEN ;
: INCLUDE-FILE ( i*x fileid -- j*x )  (PUSH-SOURCE) 0 0 (FILE-SOURCE) (INCLUDE-LOOP) (POP-SOURCE) ;
: INCLUDED ( i*x c-addr u -- j*x )  (OPEN-INCLUDE) (PUSH-SOURCE) (FILE-SOURCE) (INCLUDE-LOOP) (POP-SOURCE) ;
: INCLUDE ( i*x "name" -- j*x )  PARSE-NAME INCLUDED ;
: REQUIRED ( i*x c-addr u -- j*x )  2DUP (INCLUDED?) IF 2DROP ELSE INCLUDED THEN ;
: REQUIRE ( i*x "name" -- j*x )  PARSE-NAME REQUIRED ;
: NEEDS ( i*x "name" -- j*x )  REQUIRE ;
: LOAD ( i*x u -- j*x )  (PUSH-SOURCE) (BLOCK-SOURCE) INTERPRET (POP-SOURCE) ;
: THRU ( i*x u1 u2 -- j*x )  1+ SWAP ?DO I LOAD LOOP ;
: --> ( -- )  REFILL DROP ; IMMEDIATE

\ ---------------------------------------------------------------- simple words
: VARIABLE ( "name" -- )  CREATE 0 , ;
: 2VARIABLE ( "name" -- )  CREATE 0 , 0 , ;
: BUFFER: ( u "name" -- )  CREATE ALLOT ;
: CHARS ( n1 -- n2 ) ;
: 2ROT ( x1 x2 x3 x4 x5 x6 -- x3 x4 x5 x6 x1 x2 )  2>R 2SWAP 2R> 2SWAP ;
: ERASE ( addr u -- )  0 FILL ;
: BLANK ( addr u -- )  BL FILL ;
: NOOP ( -- ) ;
: BOUNDS ( addr u -- addr+u addr )  OVER + SWAP ;
: PERFORM ( addr -- )  @ EXECUTE ;
: DECIMAL ( -- )  10 BASE ! ;
: HEX ( -- )  16 BASE ! ;
: BINARY ( -- )  2 BASE ! ;
: OCTAL ( -- )  8 BASE ! ;
: ON ( addr -- )  -1 SWAP ! ;
: OFF ( addr -- )  0 SWAP ! ;
: 2NIP ( x1 x2 x3 x4 -- x3 x4 )  2SWAP 2DROP ;
: 2TUCK ( x1 x2 x3 x4 -- x3 x4 x1 x2 x3 x4 )  2SWAP 2OVER ;
: UNDER+ ( n1 n2 n3 -- n1+n3 n2 )  ROT + SWAP ;
: D>S ( d -- n )  DROP ;
: DMAX ( d1 d2 -- d3 )  2OVER 2OVER D< IF 2SWAP THEN 2DROP ;
: DMIN ( d1 d2 -- d3 )  2OVER 2OVER D< 0= IF 2SWAP THEN 2DROP ;
: M*/ ( d1 n1 +n2 -- d2 )  (M*/) ;
: FIELD: ( n1 "name" -- n2 )  ALIGNED 1 CELLS +FIELD ;
: CFIELD: ( n1 "name" -- n2 )  1 CHARS +FIELD ;
: BEGIN-STRUCTURE ( "name" -- struct-sys 0 )  CREATE HERE 0 0 , DOES> @ ;
: END-STRUCTURE ( struct-sys +n -- )  SWAP ! ;
: TIB ( -- c-addr )  (TIB) ;
: QUERY ( -- )  REFILL DROP ;

\ ---------------------------------------------------------------- pictured numeric output
: PAD ( -- c-addr )  BASE (PAD-OFFSET) + ;
: <# ( -- )  PAD HLD ! ;
: HOLD ( char -- )
  HLD @ 1- DUP BASE (HOLD-OFFSET) + U< IF -17 THROW THEN  DUP HLD ! C! ;
: HOLDS ( c-addr u -- )  BEGIN DUP WHILE 1- 2DUP + C@ HOLD REPEAT 2DROP ;
: >DIGIT ( u -- char )  DUP 9 > IF 7 + THEN [CHAR] 0 + ;
: # ( ud1 -- ud2 )  BASE @ UD/MOD ROT >DIGIT HOLD ;
: #S ( ud1 -- ud2 )  BEGIN # 2DUP OR 0= UNTIL ;
: #> ( xd -- c-addr u )  2DROP HLD @ PAD OVER - ;
: SIGN ( n -- )  0< IF [CHAR] - HOLD THEN ;
: D.R ( d n -- )  >R TUCK DABS <# #S ROT SIGN #> R> OVER - SPACES TYPE ;
: D. ( d -- )  0 D.R SPACE ;
: . ( n -- )  S>D D. ;
: U. ( u -- )  0 D. ;
: .R ( n1 n2 -- )  >R S>D R> D.R ;
: U.R ( u n -- )  0 SWAP D.R ;
: UD. ( ud -- )  <# #S #> TYPE SPACE ;
: ? ( a-addr -- )  @ . ;
: H. ( u -- )  BASE @ >R HEX 0 <# #S [CHAR] $ HOLD #> TYPE SPACE R> BASE ! ;
: DEC. ( n -- )  BASE @ >R DECIMAL . R> BASE ! ;
: HEX. ( u -- )  H. ;
: .BIN ( u -- )  BASE @ >R BINARY U. R> BASE ! ;

\ ---------------------------------------------------------------- terminal input
\ Waiting: let the other tasks run, then sleep a little, unless one of them
\ still has work to do.
: (IDLE) ( ms -- )  (BUSY?) IF DROP ELSE (NAP) THEN ;
: (IDLE-EVENT) ( ms -- )  (BUSY?) IF DROP 0 THEN (WAIT-EVENT) ;
: (ACCEPT-LOOP) ( -- n | -1 )
  BEGIN (ACCEPT-STEP) 0= WHILE PAUSE (TASKS?) IF 2 ELSE 100 THEN (IDLE-EVENT) REPEAT (ACCEPT-END) ;
: ACCEPT ( c-addr +n1 -- +n2 )  (ACCEPT-START) (ACCEPT-LOOP) 0 MAX ;
: REFILL ( -- flag )
  (REFILL) DUP 1 = IF
    DROP (TIB) 1023 (ACCEPT-START) (ACCEPT-LOOP)
    DUP 0< IF DROP FALSE ELSE (TIB-SET) TRUE THEN
  THEN ;

\ ---------------------------------------------------------------- top level
: (OK) ( -- )  (PROMPT) ;
: QUIT ( -- ) ( R: i*x -- )
  (QUIT-RESET) (CLEAR-ERROR)
  BEGIN
    REFILL 0= IF (END-OF-INPUT) THEN
    (CLEAR-ERROR)
    ['] INTERPRET CATCH ?DUP IF (REPORT-ERROR) (ABORT-RESET) ELSE (OK) THEN
  AGAIN ;

: (UNCAUGHT) ( n -- )
  (BOOTING?) IF (BOOT-FATAL) THEN
  (MAIN-TASK?) IF (REPORT-ERROR) (ABORT-RESET) QUIT THEN
  (TASK-ERROR) (TASK-EXIT) ;
' (UNCAUGHT) IS (UNCAUGHT-HOOK)

: (LOAD-ARGS) ( -- )
  BEGIN (NEXT-ARG) ?DUP WHILE 1 = IF INCLUDED ELSE EVALUATE THEN REPEAT ;

: COLD ( -- )
  (BANNER)
  ['] (LOAD-ARGS) CATCH ?DUP IF (REPORT-ERROR) (ABORT-RESET) THEN
  QUIT ;

\ ---------------------------------------------------------------- floating point
: FVARIABLE ( "name" -- )  CREATE FALIGN 0 , ;
: FFIELD: ( n1 "name" -- n2 )  FALIGNED 1 FLOATS +FIELD ;
: SFFIELD: ( n1 "name" -- n2 )  SFALIGNED 1 SFLOATS +FIELD ;
: DFFIELD: ( n1 "name" -- n2 )  DFALIGNED 1 DFLOATS +FIELD ;
: F, ( F: r -- )  FALIGN HERE 1 FLOATS ALLOT F! ;
: F2* ( F: r1 -- r2 )  2E0 F* ;
: F2/ ( F: r1 -- r2 )  2E0 F/ ;
: 1/F ( F: r1 -- r2 )  1E0 FSWAP F/ ;
: FSQUARE ( F: r1 -- r2 )  FDUP F* ;
: PI ( F: -- r )  3.141592653589793E0 ;
: DEG>RAD ( F: r1 -- r2 )  PI F* 180E0 F/ ;
: RAD>DEG ( F: r1 -- r2 )  180E0 F* PI F/ ;

\ ---------------------------------------------------------------- multitasking
: MS ( u -- )
  (TASKS?) 0= IF (MS) EXIT THEN
  (MAIN-TASK?) IF
    TICKS +  BEGIN PAUSE DUP TICKS - DUP 0> WHILE 5 MIN (IDLE) REPEAT 2DROP
  ELSE (SLEEP-TASK) PAUSE THEN ;
: KEY ( -- char )
  BEGIN KEY? 0= WHILE PAUSE (TASKS?) IF 2 ELSE 200 THEN (IDLE-EVENT) REPEAT (KEY) ;
: EKEY ( -- x )
  BEGIN EKEY? 0= WHILE PAUSE (TASKS?) IF 2 ELSE 200 THEN (IDLE-EVENT) REPEAT (EKEY) ;
: ACTIVATE ( task -- )  R> SWAP (ACTIVATE) ;
: STOP ( -- )  (STOP-SELF) PAUSE ;
: TCP-ACCEPT ( fileid1 -- fileid2 ior )  \ other tasks run while it waits
  BEGIN DUP FILE-READY? 0= WHILE 20 MS REPEAT (TCP-ACCEPT) ;
: KEY-WAIT ( -- )  KEY DROP ;

\ ---------------------------------------------------------------- strings and misc
: /STRING ( c-addr1 u1 n -- c-addr2 u2 )  ROT OVER + -ROT - ;
: .STRING ( c-addr u -- )  TYPE ;
: CHAR- ( c-addr -- c-addr' )  1- ;
: TRAVERSE-WORDLIST ( i*x xt wid -- j*x )
  (WID>FIRST) BEGIN DUP WHILE
    2DUP 2>R SWAP EXECUTE 0= IF 2R> 2DROP EXIT THEN 2R> (NAME>NEXT)
  REPEAT 2DROP ;
: ID. ( nt -- )  NAME>STRING TYPE SPACE ;
: OUTFILE-EXECUTE ( i*x xt fileid -- j*x )
  OUTFILE @ >R OUTFILE ! CATCH R> OUTFILE ! THROW ;

\ ---------------------------------------------------------------- sound
: SOUND-WAIT ( -- )  BEGIN SOUND-BUSY? WHILE 5 MS REPEAT ;
: TONE ( freq ms -- )  SOUND SOUND-WAIT ;
: BEEP ( -- )  880 120 TONE ;

\ ---------------------------------------------------------------- editors
: (EDIT-WAIT) ( -- result )  BEGIN PAUSE 20 (IDLE) (EDIT-POLL) UNTIL ;
: EDIT-FILE ( c-addr u -- )
  (EDIT-NAME)
  BEGIN (EDIT-OPEN) (EDIT-WAIT) 1 = WHILE
    (CLEAR-LAST-ERROR) (CLEAR-ERROR) FRESH-LINE
    (EDIT-PATH) ['] INCLUDED CATCH ?DUP IF
      (REPORT-ERROR) 2DROP (EDIT-ERROR?) 0= IF EXIT THEN
    ELSE EXIT THEN
  REPEAT ;
: EDIT ( "name" -- )  PARSE-NAME EDIT-FILE ;
: ED ( "name" -- )  EDIT ;
: LOCATE ( "name" -- )  (LOCATE) IF 0 0 EDIT-FILE THEN ;
: VIEW ( "name" -- )  LOCATE ;
: (BEDIT-WAIT) ( -- result )  BEGIN PAUSE 20 (IDLE) (BLOCK-EDIT-POLL) UNTIL ;
: BEDIT ( u -- )
  BEGIN
    DUP SCR ! DUP (BLOCK-EDIT-OPEN)
    BEGIN (BEDIT-WAIT) DUP 6 = WHILE DROP (BLOCK-EDIT-SAVE) REPEAT
    (BLOCK-EDIT-STORE)
    CASE
      0 OF DROP EXIT ENDOF
      4 OF LOAD EXIT ENDOF
      2 OF 1- 1 MAX ENDOF
      3 OF 1+ ENDOF
      5 OF DROP (BEDIT-GOTO) ENDOF
    ENDCASE
  AGAIN ;
: EDIT-BLOCK ( u -- )  BEDIT ;

(BOOT-DONE)
