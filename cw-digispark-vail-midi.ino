#include "src/usbmidi.h"
#include <avr/io.h>

#define dpb PB2
#define hpb PB0
#define lpb PB1

byte sm;
byte dd;
byte hd;
byte kd;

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

void say_s()
{
  byte i;

  for (i = 0; i < 3; i++) {
    lo(1);
    delay(60);
    lo(0);
    delay(60);
  }
}

void setup()
{
  DDRB &= (byte)~(_BV(dpb) | _BV(hpb));
  PORTB |= _BV(dpb) | _BV(hpb);
  DDRB |= _BV(lpb);

  unsigned long t = millis();
  unsigned long h = 0;

  while (millis() - t < 1500) {
    USBMIDI.poll();
    while (USBMIDI.available()) USBMIDI.read();

    if (gd() || gh()) {
      if (!h) h = millis();

      if (millis() - h > 900) {
        sm = 1;
        break;
      }
    } else h = 0;
  }

  dd = gd();
  hd = gh();
  kd = dd || hd;

  if (sm) say_s();
  lo(0);
}

void loop()
{
  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();

  byte d = gd();
  byte h = gh();

  if (sm) {
    byte k = d || h;

    if (k != kd) {
      kd = k;

      sn(0, k);
      USBMIDI.flush();
    }

    lo(k);
    return;
  }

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
