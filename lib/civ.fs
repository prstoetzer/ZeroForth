\ civ.fs -- talk to Icom radios with CI-V over a serial port.
\ REQUIRE civ.fs
\
\   $94 TO CIV-RADIO                       \ the radio's CI-V address
\   S" /dev/ttyUSB0" 19200 CIV-OPEN        \ the port and its speed
\   CIV-FREQ@ .MHZ                         \ 14.074.000
\   7030000 CIV-FREQ!
\   CIV-MODE@ .CIV-MODE                    \ CW
\   3 CIV-MODE!                            \ CW (see .CIV-MODE for numbers)
\   CIV-CLOSE
\
\ Common addresses: IC-7300 $94, IC-705 $A4, IC-9700 $A2, IC-7610 $98,
\ IC-7100 $88, IC-821 $4C, IC-910 $60, IC-706MkIIG $58. The radio's CI-V
\ speed must match (or be set to Auto).

$94 VALUE CIV-RADIO                   \ the radio
$E0 VALUE CIV-ME                      \ this computer
0 VALUE CIV                           \ the serial port, 0 when closed

CREATE CIV-OUT 32 ALLOT   0 VALUE CIV-N      \ the frame being sent
CREATE CIV-IN  64 ALLOT   0 VALUE CIV-LEN    \ the frame received: to from cmd data...
CREATE CIV-ONE 1 ALLOT

: CIV-OPEN ( c-addr u baud -- )  SERIAL-OPEN THROW TO CIV ;
: CIV-CLOSE ( -- )  CIV IF CIV CLOSE-FILE DROP 0 TO CIV THEN ;
: ?CIV ( -- )  CIV 0= ABORT" no radio: use CIV-OPEN first" ;

\ Building and sending a frame: FE FE radio me cmd data... FD
: >CIV ( byte -- )  CIV-OUT CIV-N + C!  CIV-N 1+ 31 MIN TO CIV-N ;
: CIV-START ( cmd -- )  0 TO CIV-N  $FE >CIV $FE >CIV CIV-RADIO >CIV CIV-ME >CIV >CIV ;
: CIV-SEND ( -- )  ?CIV $FD >CIV  CIV-OUT CIV-N CIV WRITE-FILE THROW ;

\ One byte, or -1 if nothing comes for half a second.
: CIV-BYTE ( -- byte | -1 )
  CIV-ONE 1 CIV READ-FILE THROW  IF CIV-ONE C@ ELSE -1 THEN ;

\ Read the next frame into CIV-IN; false on a timeout.
: CIV-FRAME? ( -- flag )
  0 TO CIV-LEN
  BEGIN CIV-BYTE DUP 0< IF DROP FALSE EXIT THEN $FE = UNTIL
  BEGIN CIV-BYTE DUP $FE = WHILE DROP REPEAT
  BEGIN DUP 0< IF DROP FALSE EXIT THEN  DUP $FD <> WHILE
    CIV-IN CIV-LEN + C!  CIV-LEN 1+ 63 MIN TO CIV-LEN  CIV-BYTE
  REPEAT DROP TRUE ;

\ The next frame from the radio to us; the echo of our own frames and
\ broadcasts to other stations are skipped.
: CIV-REPLY ( -- )
  BEGIN
    CIV-FRAME? 0= ABORT" no answer from the radio"
    CIV-IN C@ CIV-ME =  CIV-IN 1+ C@ CIV-RADIO =  AND
  UNTIL ;

: CIV-CMD ( -- cmd )  CIV-IN 2 + C@ ;
: CIV-DATA ( -- c-addr u )  CIV-IN 3 +  CIV-LEN 3 - 0 MAX ;

\ Wait for the reply to command cmd.
: CIV-ANSWER ( cmd -- )
  BEGIN CIV-REPLY  DUP CIV-CMD = UNTIL DROP ;

\ Wait for OK ($FB) or NG ($FA).
: CIV-ACK ( -- )
  BEGIN CIV-REPLY  CIV-CMD $FA = ABORT" the radio refused the command"  CIV-CMD $FB = UNTIL ;

\ Frequencies are 5 bytes of BCD, least significant first.
: BCD> ( byte -- n )  DUP 4 RSHIFT 10 * SWAP $F AND + ;
: >BCD ( n -- byte )  10 /MOD 4 LSHIFT OR ;

: CIV-FREQ@ ( -- hz )
  $03 CIV-START CIV-SEND  $03 CIV-ANSWER
  0  5 0 DO  CIV-DATA DROP 4 I - + C@ BCD>  SWAP 100 * +  LOOP ;

: CIV-FREQ! ( hz -- )
  $05 CIV-START
  5 0 DO  100 /MOD SWAP >BCD >CIV  LOOP DROP
  CIV-SEND CIV-ACK ;

\ Modes: 0 LSB, 1 USB, 2 AM, 3 CW, 4 RTTY, 5 FM, 7 CW-R, 8 RTTY-R, $17 DV.
: CIV-MODE@ ( -- mode )  $04 CIV-START CIV-SEND  $04 CIV-ANSWER  CIV-DATA DROP C@ ;
: CIV-MODE! ( mode -- )  $06 CIV-START >CIV CIV-SEND CIV-ACK ;

: CIV-MODE-NAME ( mode -- c-addr u )
  CASE
    0 OF S" LSB" ENDOF   1 OF S" USB" ENDOF   2 OF S" AM" ENDOF
    3 OF S" CW" ENDOF    4 OF S" RTTY" ENDOF  5 OF S" FM" ENDOF
    6 OF S" WFM" ENDOF   7 OF S" CW-R" ENDOF  8 OF S" RTTY-R" ENDOF
    $17 OF S" DV" ENDOF  S" ?" ROT
  ENDCASE ;
: .CIV-MODE ( mode -- )  CIV-MODE-NAME TYPE SPACE ;

\ Print a frequency as MHz.kHz.Hz (rigctl.fs has the same word).
[UNDEFINED] .MHZ [IF]
: .MHZ ( hz -- )
  BASE @ >R DECIMAL
  0 <# # # # [CHAR] . HOLD # # # [CHAR] . HOLD #S #> TYPE SPACE
  R> BASE ! ;
[THEN]
