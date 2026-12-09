\ blink.fs -- blink an LED and read a button with the GPIO pins.
\ INCLUDE examples/blink.fs
\
\ Wire an LED (with a 330 ohm resistor) from a GPIO pin to ground, and a
\ push button from another pin to ground. Pin numbers are the Raspberry
\ Pi's GPIO (BCM) numbers. Then try:
\   5 BLINK          blink the LED on GPIO 5 in the background
\   200 TO BLINK-MS  blink faster
\   NO-BLINK         stop
\   6 BUTTON         show the button on GPIO 6 until a key is pressed
\
\ Shows: a background task that keeps running while you type.

5 VALUE LED            \ the pin the LED is on
500 VALUE BLINK-MS     \ time on, and time off

TASK BLINKER
: BLINK ( pin -- )
  TO LED  LED OUTPUT
  BLINKER ACTIVATE
  BEGIN LED TOGGLE BLINK-MS MS AGAIN ;

: NO-BLINK ( -- )  BLINKER KILL  LED LOW ;

\ The input has a pull-up resistor: the pin reads high until the button
\ connects it to ground.
: PRESSED? ( pin -- flag )  PIN@ 0= ;

: BUTTON ( pin -- )
  DUP INPUT-PULLUP
  ." Press the button; any key stops." CR
  0 SWAP                                  ( presses pin )
  BEGIN
    DUP PRESSED? IF
      SWAP 1+ DUP ." Pressed " . CR SWAP  BEEP
      BEGIN DUP PRESSED? WHILE 10 MS REPEAT       \ wait for release
      20 MS                                         \ and for the bounce
    THEN
    10 MS
  KEY? UNTIL KEY DROP
  RELEASE-PIN DROP ;

.( Wire an LED to a GPIO pin, then type 5 BLINK where 5 is the pin number.) CR
