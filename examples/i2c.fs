\ i2c.fs -- find I2C devices and read a temperature sensor.
\ INCLUDE examples/i2c.fs
\
\ I2C-SCAN shows every address that answers. Plug an M5Stack ENV unit (or
\ any SHT30/SHT31 sensor, address $44) into the Grove port and type
\   GROVE-I2C TRUE GROVE-POWER   (once: the port to I2C, and its 5 V on)
\   WEATHER                      (temperature and humidity)
\ The Grove port is I2C bus 1 here; use I2C-BUS to choose another.
\
\ Shows: I2C transfers, bytes in memory, and floating-point scaling.

$44 VALUE SHT-ADDR
CREATE SHT-DATA 6 ALLOT

\ Ask for one measurement: command $2400 (high repeatability), then wait
\ for the sensor and read 6 bytes: temperature, CRC, humidity, CRC.
: SHT-MEASURE ( -- )
  $24 SHT-DATA C!  $00 SHT-DATA 1+ C!
  SHT-DATA 2 SHT-ADDR I2C-WRITE THROW
  20 MS
  SHT-DATA 6 SHT-ADDR I2C-READ THROW ;

: BE16 ( addr -- u )  DUP C@ 8 LSHIFT SWAP 1+ C@ OR ;     \ big-endian 16 bits

\ Datasheet formulas: T = -45 + 175 * raw / 65535, RH = 100 * raw / 65535
: CELSIUS ( F: -- r )  SHT-DATA BE16 S>F 175E0 F* 65535E0 F/ 45E0 F- ;
: HUMIDITY ( F: -- r )  SHT-DATA 3 + BE16 S>F 100E0 F* 65535E0 F/ ;

: WEATHER ( -- )
  SHT-ADDR I2C-PROBE 0= IF ." No SHT30 at address " SHT-ADDR H. CR EXIT THEN
  SHT-MEASURE
  ." Temperature " CELSIUS 1 F.R ." C   "
  ." Humidity " HUMIDITY 0 F.R ." %" CR ;

\ Show a block of registers of any device in hex, for exploring:
\   0 16 $68 REGS
: REGS ( first count addr -- )
  BASE @ >R HEX
  ROT ROT 0 DO
    DUP I + 2 PICK I2C-REG@  0 <# # # #> TYPE SPACE
  LOOP 2DROP CR
  R> BASE ! ;

.( I2C-SCAN lists the devices; WEATHER reads an SHT30.) CR
