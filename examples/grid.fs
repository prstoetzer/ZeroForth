\ grid.fs -- Maidenhead locators: where is that station, and how far?
\ INCLUDE examples/grid.fs
\
\ Uses the library lib/maidenhead.fs. Set your own locator with
\   S" FN31pr" MY-GRID!
\ then   S" JO65" FROM-ME   shows distance and beam heading to any locator,
\ and    41.7148E0 -72.7273E0 LATLON>GRID TYPE   turns a position into one.

REQUIRE maidenhead.fs

CREATE MY-GRID 8 ALLOT   0 VALUE MY-LEN
: MY-GRID! ( c-addr u -- )
  2DUP GRID>LATLON FDROP FDROP           \ check it first
  8 MIN DUP TO MY-LEN MY-GRID SWAP MOVE ;
S" FN31pr" MY-GRID!                      \ W1AW, Newington CT: change to yours

: FROM-ME ( c-addr u -- )  MY-GRID MY-LEN 2SWAP .PATH CR ;

\ A compass rose with the great-circle heading to a locator.
: ARROW ( F: degrees -- )
  DEG>RAD FSINCOS                         ( F: sin cos )
  160 85                                  ( centre )
  FOVER 60E0 F* F>S 160 +  FDUP 60E0 F* F>S NEGATE 85 +  LINE
  FDROP FDROP ;

: BEAM ( c-addr u -- )
  GRAPHICS BLACK PAPER CLS
  NAVY COLOR 160 85 70 FILL-CIRCLE  SKY COLOR 160 85 70 CIRCLE
  WHITE COLOR S" N" 157 6 DRAW-TEXT  S" S" 157 154 DRAW-TEXT
  S" E" 234 79 DRAW-TEXT  S" W" 80 79 DRAW-TEXT
  2DUP MY-GRID MY-LEN 2SWAP GRID-BEARING FDUP
  GOLD COLOR ARROW
  WHITE COLOR 160 85 3 FILL-CIRCLE
  MY-GRID MY-LEN 2SWAP GRID-DISTANCE
  LIGHT-GRAY COLOR
  S" km" 270 4 DRAW-TEXT  F>S 0 <# #S #> 270 18 DRAW-TEXT
  S" Heading" 4 4 DRAW-TEXT  F>S 0 <# #S #> 4 18 DRAW-TEXT
  S" Press a key" TOAST KEY DROP ;

.( From ) MY-GRID MY-LEN TYPE .( :) CR
S" IO91wm" FROM-ME          \ London
S" PM95vq" FROM-ME          \ Tokyo
S" QF56od" FROM-ME          \ Sydney
S" JO65" FROM-ME            \ Copenhagen
CR .( Try:  S" PM95" BEAM   or   51.5E0 -0.13E0 LATLON>GRID TYPE) CR
