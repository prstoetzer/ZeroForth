\ startup.fs -- ZeroForth runs this file every time it starts.
\ It lives in ~/forth/startup.fs: EDIT startup to change it.
\ Remove the \ at the start of a line to turn that setting on.

\ 0 FONT              \ small text: 64 columns instead of 53
\ FALSE STATUS-BAR    \ hide the status bar
\ 60 BACKLIGHT        \ screen brightness in percent
\ 50 VOLUME           \ sound volume in percent
\ 25 WPM 15 FARNSWORTH 600 CW-PITCH     \ Morse code settings
\ HEX                 \ numbers in hexadecimal

\ Load the words you use every day:
\ REQUIRE maidenhead.fs
\ INCLUDE mywords.fs

\ Your own words can go straight in here too:
: HI ( -- )  ." Hello! " .DATE .TIME CR ;
