\ ir-remote.fs -- an infrared remote control.
\ INCLUDE examples/ir-remote.fs
\
\ IR-NEC sends the NEC code that most TVs and many other gadgets use: an
\ address (which device) and a command (which button). LISTEN shows the
\ codes your own remote sends, so you can copy them.
\   TV-POWER      LG television power button
\   LISTEN        show received codes until a key is pressed
\
\ Shows: CREATE ... DOES> to make a word for every button.

\ BUTTON makes a word that sends one NEC code when it runs.
: BUTTON ( address command "name" -- )
  CREATE , ,
  DOES> DUP CELL+ @ SWAP @ IR-NEC THROW ;

\ Codes for LG televisions (address $04).
$04 $08 BUTTON TV-POWER
$04 $02 BUTTON TV-VOLUME-UP
$04 $03 BUTTON TV-VOLUME-DOWN
$04 $00 BUTTON TV-CHANNEL-UP
$04 $01 BUTTON TV-CHANNEL-DOWN
$04 $09 BUTTON TV-MUTE

: LISTEN ( -- )
  ." Point a remote at the CardputerZero and press its buttons." CR
  ." Any key stops." CR
  BEGIN
    IR-RECEIVE IF ." code " H. CR THEN
    20 MS
  KEY? UNTIL KEY DROP ;

.( Type TV-POWER to switch an LG television on or off, or LISTEN.) CR
