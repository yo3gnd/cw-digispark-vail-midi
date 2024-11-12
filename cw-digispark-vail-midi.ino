#include "src/usbmidi.h"
#include "cw.h"
#include "keyer.h"
#include <avr/io.h>

#define dpb PB2
#define hpb PB0
#define lpb PB1
#define dit_ms 60

byte sm;
byte dd;
byte hd;
byte kd;
byte straight_output;
byte keyer_output;
byte keyer_state;
byte kp[2];
byte pm;
byte ke;
byte lk;
byte mn[8];
byte mv[8];
byte mi;
byte mq;
unsigned long et;

byte gpio_read_dit()
{
  return !(PINB & _BV(dpb));
}

byte gpio_read_dah()
{
  return !(PINB & _BV(hpb));
}

void set_led(byte v)
{
  if (v) PORTB |= _BV(lpb);
  else PORTB &= (byte)~_BV(lpb);
}

void midi_note(byte n, byte v)
{
  USBMIDI.write(v ? 0x90 : 0x80);
  USBMIDI.write(n);
  USBMIDI.write(v ? 0x7f : 0x00);
}

void update_output()
{
  set_led(straight_output || keyer_output);
}

void send_note(byte n, byte v)
{
  midi_note(n, v);
  USBMIDI.flush();
}

void send_straight(byte v)
{
  straight_output = v;
  midi_note(0, v);
  USBMIDI.flush();
  update_output();
}

void mq_add(byte n, byte v)
{
  byte t;

  if (mq > 7) return;

  t = mi + mq;
  if (t > 7) t -= 8;

  mn[t] = n;
  mv[t] = v;
  mq++;
}

void mq_send()
{
  if (!mq) return;

  send_note(mn[mi], mv[mi]);
  mi++;
  if (mi > 7) mi = 0;
  mq--;
}

void keyer_set(byte k, byte v)
{
  kp[k] = v;
  if (!v) return;

  lk = k;
  if (keyer_state != keyer_idle) pm |= _BV(k);
}

byte keyer_next()
{
  byte o;

  if (ke < 2) {
    o = ke ^ 1;

    if (pm & _BV(o)) return o;
    if (kp[0] && kp[1]) return o;
    if (kp[ke]) return ke;
    if (pm & _BV(ke)) return ke;
    return 255;
  }

  if (kp[0] && kp[1]) return lk;
  if (kp[0]) return 0;
  if (kp[1]) return 1;
  return 255;
}

void keyer_start(byte e)
{
  ke = e;
  pm = 0;
  keyer_state = e ? keyer_dah : keyer_dit;
  et = millis() + (e ? dit_ms * 3 : dit_ms);
  keyer_output = 1;
  update_output();
}

void keyer_tick()
{
  if (keyer_state == keyer_idle) {
    byte e = keyer_next();
    if (e != 255) keyer_start(e);
    return;
  }

  if ((long)(millis() - et) < 0) return;

  if (keyer_state == keyer_dit || keyer_state == keyer_dah) {
    keyer_output = 0;
    update_output();
    keyer_state = keyer_gap;
    et = millis() + dit_ms;
    return;
  }

  byte e = keyer_next();
  if (e != 255) keyer_start(e);
  else {
    keyer_state = keyer_idle;
    ke = 255;
    pm = 0;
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

    if (gpio_read_dit() || gpio_read_dah()) {
      if (!h) h = millis();

      if (millis() - h > 900) {
        sm = 1;
        break;
      }
    } else h = 0;
  }

  dd = gpio_read_dit();
  hd = gpio_read_dah();
  kd = dd || hd;
  kp[0] = dd;
  kp[1] = hd;
  pm = 0;
  ke = 255;
  lk = hd ? 1 : 0;

  PORTB &= (byte)~_BV(lpb);
  delay(300);
  if (sm) say_st();
  else say_pd();
  update_output();
}

void loop()
{
  byte d = gpio_read_dit();
  byte h = gpio_read_dah();
  byte md = 0;
  byte mh = 0;

  if (sm) {
    byte k = d || h;

    if (k != kd) {
      kd = k;

      send_straight(k);
    }

    return;
  }

  if (d != dd) {
    dd = d;
    keyer_set(0, d);
    md = 1;
  }

  if (h != hd) {
    hd = h;
    keyer_set(1, h);
    mh = 1;
  }

  keyer_tick();

  if (md) mq_add(1, d);
  if (mh) mq_add(2, h);

  mq_send();

  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();
}
