\ maidenhead.fs -- Maidenhead grid locators, distances and bearings.
\ REQUIRE maidenhead.fs
\
\   41.7148E0 -72.7273E0 LATLON>GRID TYPE           \ FN31pr
\   S" FN31pr" GRID>LATLON F. F.                     \ the centre: lon, lat
\   S" FN31pr" S" IO91wm" GRID-DISTANCE 0 F.R       \ kilometres
\   S" FN31pr" S" IO91wm" GRID-BEARING 0 F.R        \ degrees true
\   S" FN31pr" S" IO91wm" .PATH                      \ all of it
\
\ Latitudes are positive north and longitudes positive east. Locators of
\ 2, 4, 6 or 8 characters are accepted, in either case.

6371.0088E0 FCONSTANT EARTH-KM        \ the mean radius of the Earth
CREATE GRID-BUF 8 ALLOT

0E0 FVALUE GLAT   0E0 FVALUE GLON     \ working position, degrees
0E0 FVALUE GW     0E0 FVALUE GH       \ working square size, degrees

: >GRID ( n char i -- )  >R + R> GRID-BUF + C! ;

\ The 6-character locator of a position (in a buffer that is reused).
: LATLON>GRID ( F: lat lon -- ) ( -- c-addr u )
  180E0 F+ 0E0 FMAX 359.999999E0 FMIN TO GLON
   90E0 F+ 0E0 FMAX 179.999999E0 FMIN TO GLAT
  GLON 20E0 F/ F>S            [CHAR] A 0 >GRID
  GLAT 10E0 F/ F>S            [CHAR] A 1 >GRID
  GLON 20E0 FMOD 2E0 F/ F>S   [CHAR] 0 2 >GRID
  GLAT 10E0 FMOD F>S          [CHAR] 0 3 >GRID
  GLON 2E0 FMOD 12E0 F* F>S   [CHAR] a 4 >GRID
  GLAT 1E0 FMOD 24E0 F* F>S   [CHAR] a 5 >GRID
  GRID-BUF 6 ;

\ The value of character i of a locator, checked against its range.
: GRID-CHAR ( c-addr i base-char limit -- n )
  {: base limit :}  + C@ TOUPPER
  base [CHAR] a = IF [CHAR] A ELSE base THEN  -
  DUP 0 limit WITHIN 0= ABORT" not a grid locator" ;

\ Add the next pair of locator characters: the square shrinks by n.
: REFINE ( c-addr i base-char n -- )
  {: a i base n :}
  GW n S>F F/ TO GW   GH n S>F F/ TO GH
  a i base n GRID-CHAR S>F GW F* GLON F+ TO GLON
  a i 1+ base n GRID-CHAR S>F GH F* GLAT F+ TO GLAT ;

\ The centre of a locator's square, in degrees.
: GRID>LATLON ( c-addr u -- ) ( F: -- lat lon )
  {: a u :}
  u 2 = u 4 = OR u 6 = OR u 8 = OR 0= ABORT" not a grid locator"
  360E0 TO GW  180E0 TO GH  -180E0 TO GLON  -90E0 TO GLAT
  a 0 [CHAR] A 18 REFINE
  u 4 >= IF a 2 [CHAR] 0 10 REFINE THEN
  u 6 >= IF a 4 [CHAR] a 24 REFINE THEN
  u 8 >= IF a 6 [CHAR] 0 10 REFINE THEN
  GLAT GH F2/ F+   GLON GW F2/ F+ ;

\ Two points, in radians.
0E0 FVALUE LAT1  0E0 FVALUE LON1  0E0 FVALUE LAT2  0E0 FVALUE LON2

: TWO-POINTS ( c-addr1 u1 c-addr2 u2 -- )
  GRID>LATLON DEG>RAD TO LON2 DEG>RAD TO LAT2
  GRID>LATLON DEG>RAD TO LON1 DEG>RAD TO LAT1 ;

\ Great-circle distance by the haversine formula.
: DISTANCE ( F: -- km )
  LAT2 LAT1 F- F2/ FSIN FSQUARE
  LAT1 FCOS LAT2 FCOS F*  LON2 LON1 F- F2/ FSIN FSQUARE F*  F+
  FSQRT 1E0 FMIN FASIN F2* EARTH-KM F* ;

\ The initial bearing from point 1 to point 2, degrees from true north.
: BEARING ( F: -- degrees )
  LON2 LON1 F- FSIN LAT2 FCOS F*
  LAT1 FCOS LAT2 FSIN F*  LAT1 FSIN LAT2 FCOS F*  LON2 LON1 F- FCOS F*  F-
  FATAN2 RAD>DEG 360E0 F+ 360E0 FMOD ;

: SWAP-POINTS ( -- )  LAT1 LAT2 TO LAT1 TO LAT2  LON1 LON2 TO LON1 TO LON2 ;

: GRID-DISTANCE ( c-addr1 u1 c-addr2 u2 -- ) ( F: -- km )  TWO-POINTS DISTANCE ;
: GRID-BEARING ( c-addr1 u1 c-addr2 u2 -- ) ( F: -- degrees )  TWO-POINTS BEARING ;
: KM>MILES ( F: km -- miles )  1.609344E0 F/ ;

\ Distance and bearings between two locators, in words.
: .PATH ( c-addr1 u1 c-addr2 u2 -- )
  2OVER TYPE ."  to " 2DUP TYPE ." : "
  TWO-POINTS
  DISTANCE FDUP 0 F.R ." km (" KM>MILES 0 F.R ." mi), heading "
  BEARING 0 F.R ." deg, back " SWAP-POINTS BEARING 0 F.R ." deg" ;
