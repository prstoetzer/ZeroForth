\ morse-trainer.fs -- learn Morse code by ear with the Koch method.
\ INCLUDE examples/morse-trainer.fs, then TRAIN.
\
\ You hear groups of five characters at full speed with extra space between
\ them (Farnsworth timing). Type what you heard and press Enter; an empty
\ line ends the session. Start with two characters; when you score 90%
\ type NEXT-LESSON to add one more. ? and Enter repeats a group.

S" KMURESNAPTLWI.JZ=FOY,VG5/Q92H38B?47C1D60X" 2CONSTANT KOCH

2 VALUE LESSON                  \ how many characters are in use
20 VALUE CHAR-WPM               \ speed of each character
10 VALUE OVERALL-WPM            \ overall speed, with the extra spacing
5 CONSTANT GROUP-SIZE

CREATE SENT GROUP-SIZE ALLOT
CREATE HEARD 40 ALLOT
0 VALUE CORRECT   0 VALUE TOTAL

: KOCH-CHAR ( n -- char )  KOCH DROP + C@ ;
: .LESSON ( -- )
  ." Lesson " LESSON 1- . ." : " KOCH DROP LESSON TYPE CR ;

: NEW-GROUP ( -- )
  GROUP-SIZE 0 DO  LESSON RANDOM KOCH-CHAR SENT I + C!  LOOP ;

: SEND-GROUP ( -- )
  CHAR-WPM WPM  OVERALL-WPM FARNSWORTH  SINE-WAVE WAVEFORM
  SENT GROUP-SIZE MORSE SOUND-WAIT ;

\ Show the group: green where you were right, red where you were wrong.
: MARK ( n -- )
  SPACE  GROUP-SIZE 0 DO
    I OVER < IF HEARD I + C@ TOUPPER ELSE BL THEN
    SENT I + C@ 2DUP = IF
      GREEN FG EMIT DROP  CORRECT 1+ TO CORRECT
    ELSE
      RED FG EMIT DROP
    THEN
  LOOP DROP NORMAL
  GROUP-SIZE TOTAL + TO TOTAL ;

: SCORE ( -- percent )  TOTAL IF CORRECT 100 TOTAL */ ELSE 0 THEN ;

: TRAIN ( -- )
  0 TO CORRECT  0 TO TOTAL
  CR .LESSON ." Listen, then type the five characters. Empty line: stop." CR
  BEGIN
    NEW-GROUP SEND-GROUP
    BEGIN
      HEARD 40 ACCEPT
      DUP 1 = HEARD C@ [CHAR] ? = AND
    WHILE DROP SEND-GROUP REPEAT
    DUP
  WHILE
    MARK CR
  REPEAT DROP
  CR TOTAL IF
    ." Score: " SCORE . ." % of " TOTAL . ." characters." CR
    SCORE 90 >= IF ." Well done! Type NEXT-LESSON to add a character." CR THEN
  THEN ;

: NEXT-LESSON ( -- )  LESSON 1+ KOCH NIP MIN TO LESSON  .LESSON ;
: PREVIOUS-LESSON ( -- )  LESSON 1- 2 MAX TO LESSON  .LESSON ;

\ Hear any text, or the code for every character in the lesson.
: SEND ( "text" -- )  0 PARSE CHAR-WPM WPM 0 FARNSWORTH MORSE ;
: LETTERS ( -- )
  LESSON 0 DO
    I KOCH-CHAR DUP EMIT SPACE MORSE-CODE TYPE CR
    I KOCH-CHAR PAD C! PAD 1 MORSE SOUND-WAIT 300 MS
  LOOP ;

.LESSON
.( Type TRAIN to start, LETTERS to hear the lesson's characters,) CR
.( SEND CQ DE N0CALL to hear any text.) CR
