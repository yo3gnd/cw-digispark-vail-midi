#include "src/usbmidi.h"
#include "cw.h"
#include <avr/io.h>

#define dpb PB2
#define hpb PB0
#define lpb PB1

byte sm;
byte dd;
byte hd;
byte kd;
byte o0;
byte o1;
byte o2;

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

void up_o()
{
  lo(o0 || o1 || o2);
}

void sx(byte n, byte v)
{
  if (n == 0) o0 = v;
  if (n == 1) o1 = v;
  if (n == 2) o2 = v;

  sn(n, v);
  USBMIDI.flush();
  up_o();
}

void chr_gap()
{
  delay(120);
}

void say_pd()
{
  led_dit();
  led_dah();
  led_dah();
  led_dit();
  chr_gap();

  led_dah();
  led_dit();
  led_dit();
}

void say_st()
{
  led_dit();
  led_dit();
  led_dit();
  chr_gap();

  led_dah();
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

  if (sm) say_st();
  else say_pd();
  up_o();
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

      sx(0, k);
    }

    return;
  }

  if (d != dd) {
    dd = d;

    sx(1, d);
  }

  if (h != hd) {
    hd = h;

    sx(2, h);
  }
}
