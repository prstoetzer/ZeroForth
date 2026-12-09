\ sysinfo.fs -- the state of your CardputerZero at a glance.
\ INCLUDE examples/sysinfo.fs     it refreshes every two seconds; any key stops.
\
\ Shows: reading /proc files with SLURP-FILE, finding text with SEARCH,
\ number conversion with >NUMBER, and colour text with FG and AT-XY.

\ The number that follows the label in a text, or -1.
: NUMBER-AFTER ( c-addr u label-addr label-u -- n )
  DUP >R SEARCH 0= IF R> DROP 2DROP -1 EXIT THEN
  R> /STRING
  BEGIN DUP IF OVER C@ BL = ELSE FALSE THEN WHILE 1 /STRING REPEAT
  0 0 2SWAP >NUMBER 2DROP D>S ;

: PROC ( c-addr u -- c-addr2 u2 )  SLURP-FILE ;

: MEMORY ( -- total-kb free-kb )
  S" /proc/meminfo" ['] PROC CATCH IF 2DROP 0 0 EXIT THEN
  2DUP S" MemTotal:" NUMBER-AFTER >R
  2DUP S" MemAvailable:" NUMBER-AFTER >R
  DROP FREE DROP  R> R> SWAP ;

: UPTIME ( -- seconds )
  S" /proc/uptime" ['] PROC CATCH IF 2DROP 0 EXIT THEN
  OVER >R  0 0 2SWAP >NUMBER 2DROP D>S  R> FREE DROP ;

CREATE LOAD-TEXT 16 ALLOT
: LOAD-AVERAGE ( -- c-addr u )      \ the first two numbers of /proc/loadavg
  S" /proc/loadavg" ['] PROC CATCH IF 2DROP S" ?" EXIT THEN
  OVER >R  9 MIN DUP >R LOAD-TEXT SWAP MOVE  R> R> FREE DROP
  LOAD-TEXT SWAP ;

: LABEL ( c-addr u -- )  CR GRAY FG TYPE NORMAL ;
: VALUE-AT ( -- )  12 AT-XY? NIP AT-XY ;

: .UPTIME ( seconds -- )
  DUP 86400 / ?DUP IF 0 .R ." d " THEN
  DUP 3600 / 24 MOD 0 .R ." h "  60 / 60 MOD 0 .R ." m" ;

: .MB ( kb -- )  1024 / 0 .R ."  MB" ;

: REPORT ( -- )
  PAGE
  GOLD FG ." ZeroForth " NORMAL HOSTNAME TYPE  SPACE .DATE .TIME
  S" Battery" LABEL VALUE-AT
    BATTERY DUP 0< IF DROP ." n/a" ELSE
      DUP 20 < IF RED FG ELSE GREEN FG THEN 0 .R ." %" NORMAL
      CHARGING? IF ."  charging" THEN
      BATTERY-MV DUP 0> IF ."   " 0 .R ."  mV" ELSE DROP THEN
    THEN
  S" CPU" LABEL VALUE-AT
    CPU-TEMP DUP 0< IF DROP ." n/a" ELSE
      DUP 70000 > IF RED FG THEN  1000 / 0 .R ."  C" NORMAL
    THEN
    ."   load " LOAD-AVERAGE TYPE
  S" Memory" LABEL VALUE-AT
    MEMORY ?DUP IF .MB ."  free of " .MB ELSE DROP ." n/a" THEN
  S" Uptime" LABEL VALUE-AT  UPTIME .UPTIME
  S" Network" LABEL VALUE-AT
    IP-ADDRESS DUP IF TYPE ELSE 2DROP RED FG ." offline" NORMAL THEN
  S" Screen" LABEL VALUE-AT
    BACKLIGHT@ DUP 0< IF DROP ." n/a" ELSE 0 .R ." % brightness" THEN
  S" Sound" LABEL VALUE-AT  VOLUME@ 0 .R ." % volume"
  S" Forth" LABEL VALUE-AT  UNUSED 1024 / 0 .R ."  KB free, " DEPTH 0 .R ."  on the stack"
  CR CR GRAY FG ." Any key to stop" NORMAL ;

: SYSINFO ( -- )
  TEXT FALSE CURSOR!
  BEGIN REPORT  20 0 DO KEY? IF LEAVE THEN 100 MS LOOP  KEY? UNTIL
  KEY DROP TRUE CURSOR! CR ;

SYSINFO
