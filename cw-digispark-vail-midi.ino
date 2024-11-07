#include "src/usbmidi.h"
#include "cw.h"
#include <avr/io.h>

#define dpb PB2
#define hpb PB0
#define lpb PB1
#define dit_ms 60

byte sm;
byte dd;
byte hd;
byte kd;
byte o0;
byte ko;
byte st;
byte q0;
byte q1;
byte qn;
byte p0;
byte p1;
unsigned long et;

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
  lo(o0 || ko);
}

void sx(byte n, byte v)
{
  sn(n, v);
  USBMIDI.flush();
}

void s0(byte v)
{
  o0 = v;
  sn(0, v);
  USBMIDI.flush();
  up_o();
}

void qa(byte k)
{
  if (qn && q0 == k) return;
  if (qn > 1 && q1 == k) return;

  if (!qn) q0 = k;
  else if (qn == 1) q1 = k;
  else return;

  qn++;
}

byte qs()
{
  byte k;

  if (!qn) return 255;

  k = q0;
  qn--;
  if (qn) q0 = q1;
  return k;
}

void go(byte e)
{
  st = e + 1;
  et = millis() + (e ? dit_ms * 3 : dit_ms);
  ko = 1;
  up_o();
}

void tk()
{
  if (!st) {
    if (p0) qa(0);
    if (p1) qa(1);

    byte e = qs();
    if (e != 255) go(e);
    return;
  }

  if ((long)(millis() - et) < 0) return;

  if (st == 1 || st == 2) {
    ko = 0;
    up_o();
    st = 3;
    et = millis() + dit_ms;
    return;
  }

  if (p0) qa(0);
  if (p1) qa(1);

  byte e = qs();
  if (e != 255) go(e);
  else st = 0;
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
  p0 = dd;
  p1 = hd;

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

      s0(k);
    }

    return;
  }

  if (d != dd) {
    dd = d;

    sx(1, d);
    p0 = d;
    if (d) qa(0);
  }

  if (h != hd) {
    hd = h;

    sx(2, h);
    p1 = h;
    if (h) qa(1);
  }

  tk();
}
