#include "src/usbmidi.h"
#include <avr/io.h>

byte on;
unsigned long nt;

#define lpb PB1

void lo(byte v)
{
  if (v) PORTB |= _BV(lpb);
  else PORTB &= (byte)~_BV(lpb);
}

void sn(byte n, byte v)
{
  USBMIDI.write(v ? 0x90 : 0x80);
  USBMIDI.write(n);
  USBMIDI.write(v ? 0x7f : 0x00);
}

void setup()
{
  DDRB |= _BV(lpb);
  lo(0);
}

void loop()
{
  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();

  if ((long)(millis() - nt) < 0) return;

  on = !on;
  nt = millis() + (on ? 250 : 750);
  lo(on);
  sn(1, on);
  USBMIDI.flush();
}
