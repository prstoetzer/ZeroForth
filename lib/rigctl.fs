\ rigctl.fs -- control a radio through Hamlib's rigctld.
\ REQUIRE rigctl.fs
\
\ Start rigctld for your radio first, on this computer or another one:
\   rigctld -m 3073 -r /dev/ttyUSB0 -s 19200   (an IC-7300; rigctl -l lists models)
\   rigctld -m 1                                (a pretend radio, for testing)
\
\   S" localhost" 4532 RIG-OPEN
\   RIG-FREQ@ .MHZ                   \ 14.074.000
\   7030000 RIG-FREQ!
\   S" CW" 500 RIG-MODE!   RIG-MODE@ TYPE
\   TRUE RIG-PTT!   FALSE RIG-PTT!
\   RIG-STRENGTH@ .                  \ dB above S9 (S9 = 0, S0 = -54)
\   RIG-CLOSE

0 VALUE RIG                            \ the connection, 0 when closed
CREATE RIG-REPLY 256 ALLOT
CREATE RIG-MODE-BUF 16 ALLOT

: RIG-OPEN ( c-addr u port -- )  TCP-CONNECT THROW TO RIG ;
: RIG-CLOSE ( -- )  RIG IF RIG CLOSE-FILE DROP 0 TO RIG THEN ;
: ?RIG ( -- )  RIG 0= ABORT" no radio: use RIG-OPEN first" ;

: RIG-SEND ( c-addr u -- )  ?RIG RIG WRITE-LINE THROW ;
: RIG-LINE ( -- c-addr u )
  ?RIG RIG-REPLY 256 RIG READ-LINE THROW 0= ABORT" rigctld closed the connection"
  RIG-REPLY SWAP ;

: RIG-ERROR ( c-addr u -- )  ." rigctld: " TYPE CR  -1 ABORT" the radio refused" ;

\ A query: send it and return the first line of the answer.
: RIG-ASK ( c-addr u -- c-addr2 u2 )
  RIG-SEND RIG-LINE  2DUP S" RPRT" STRING-PREFIX? IF RIG-ERROR THEN ;

\ A command: send it and check the "RPRT 0" that means success.
: RIG-DO ( c-addr u -- )
  RIG-SEND RIG-LINE  2DUP S" RPRT 0" STR= IF 2DROP ELSE RIG-ERROR THEN ;

\ The whole number at the start of a reply, in decimal.
: REPLY>N ( c-addr u -- n )
  BASE @ >R DECIMAL
  OVER C@ [CHAR] - = DUP >R IF 1 /STRING THEN
  0 0 2SWAP >NUMBER 2DROP D>S  R> IF NEGATE THEN
  R> BASE ! ;

\ A command followed by a number, such as "F 14074000".
: RIG-DO-N ( n c-addr u -- )
  BASE @ >R DECIMAL
  2>R  DUP ABS 0 <# #S ROT SIGN  BL HOLD  2R> HOLDS  #>
  R> BASE !  RIG-DO ;

: RIG-FREQ@ ( -- hz )  S" f" RIG-ASK REPLY>N ;
: RIG-FREQ! ( hz -- )  S" F" RIG-DO-N ;

\ The mode name, such as USB, LSB, CW, CWR, AM, FM, RTTY, PKTUSB.
: RIG-MODE@ ( -- c-addr u )
  S" m" RIG-ASK  15 MIN  DUP >R RIG-MODE-BUF SWAP MOVE
  RIG-LINE 2DROP                       \ the passband follows on its own line
  RIG-MODE-BUF R> ;

\ Set the mode and passband in Hz (0 for the radio's normal width).
: RIG-MODE! ( c-addr u passband -- )
  BASE @ >R DECIMAL
  0 <# #S 2DROP  BL HOLD  HOLDS  S" M " HOLDS  0 0 #>
  R> BASE !  RIG-DO ;

: RIG-PTT! ( flag -- )  0<> 1 AND S" T" RIG-DO-N ;
: RIG-PTT@ ( -- flag )  S" t" RIG-ASK REPLY>N 0<> ;
: RIG-STRENGTH@ ( -- db )  S" l STRENGTH" RIG-ASK REPLY>N ;

\ Print a frequency as MHz.kHz.Hz: 14074000 .MHZ shows 14.074.000
: .MHZ ( hz -- )
  BASE @ >R DECIMAL
  0 <# # # # [CHAR] . HOLD # # # [CHAR] . HOLD #S #> TYPE SPACE
  R> BASE ! ;
