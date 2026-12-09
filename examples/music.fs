\ music.fs -- music in four voices with PLAY.
\ INCLUDE examples/music.fs     press a key to stop.
\
\ PLAY understands a music language: C D E F G A B are notes, # or + make
\ them sharp and - flat, a number after a note is its length (4 a quarter,
\ 8 an eighth, a dot makes it half as long again), R is a rest, O sets the
\ octave and < > move it, L the usual length, T the tempo, V the volume
\ (0 to 15) and W the waveform. Each VOICE plays on its own, so chords and
\ accompaniment are easy: set up every voice, then they all start together.

\ Ode to Joy (Beethoven): a melody and a bass line.
: MELODY ( -- )
  S" T120 V12 L4 O4 E E F G G F E D C C D E E. D8 D2" PLAY
  S" E E F G G F E D C C D E D. C8 C2" PLAY ;
: BASS ( -- )
  S" T120 V8 L2 O2 C G C G C F G G C G C G C F G C" PLAY ;

: ODE ( -- )
  0 VOICE TRIANGLE-WAVE WAVEFORM  MELODY
  1 VOICE SQUARE-WAVE WAVEFORM    BASS
  0 VOICE ;

\ A drum beat on voice 3 with the noise waveform.
: DRUMS ( n -- )
  3 VOICE NOISE-WAVE WAVEFORM
  0 DO  S" T120 L8 O2 V15 C V6 C V10 C V6 C V12" PLAY  LOOP
  0 VOICE SQUARE-WAVE WAVEFORM ;

\ A rising scale in each waveform.
: WAVEFORMS ( -- )
  5 0 DO
    I WAVEFORM  S" T200 L16 O4 CDEFGAB>C" PLAY  SOUND-WAIT  200 MS
  LOOP SQUARE-WAVE WAVEFORM ;

\ Wait for the music to end, or for a key.
: LISTEN ( -- )
  BEGIN SOUND-BUSY? WHILE KEY? IF KEY DROP SILENCE EXIT THEN 20 MS REPEAT ;

: CONCERT ( -- )
  SOUND? 0= IF ." No sound output was found." CR EXIT THEN
  ." Waveforms: square, sine, triangle, sawtooth, noise" CR  WAVEFORMS
  ." Ode to Joy, with drums" CR  ODE 16 DRUMS  LISTEN ;

CONCERT
.( Try: S" T180 O5 L8 CEGEC<G>C4" PLAY    or    ODE) CR
