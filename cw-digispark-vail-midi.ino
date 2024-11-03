#include "src/usbmidi.h"
#include <avr/io.h>

#define dpb PB2
#define hpb PB0
#define lpb PB1

byte dd;
byte hd;

byte gd()
{
  return !(PINB & _BV(dpb));
}

byte gh()
{
  return !(PINB & _BV(hpb));
}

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
  DDRB &= (byte)~(_BV(dpb) | _BV(hpb));
  PORTB |= _BV(dpb) | _BV(hpb);
  DDRB |= _BV(lpb);

  dd = gd();
  hd = gh();
  lo(0);
}

void loop()
{
  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();

  byte d = gd();
  byte h = gh();

  if (d != dd) {
    dd = d;

    sn(1, d);
    USBMIDI.flush();
  }

  if (h != hd) {
    hd = h;

    sn(2, h);
    USBMIDI.flush();
  }

  lo(d || h);
}
