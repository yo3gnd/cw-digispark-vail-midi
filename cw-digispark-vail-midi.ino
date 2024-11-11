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
byte q[4];
byte qn;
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

void queue_add(byte k)
{
  byte i;

  for (i = 0; i < qn; i++)
    if (q[i] == k) return;

  if (qn < 4) q[qn++] = k;
}

byte queue_shift()
{
  byte i, k;

  if (!qn) return 255;

  k = q[0];
  for (i = 1; i < qn; i++) q[i - 1] = q[i];
  qn--;
  return k;
}

void keyer_set(byte k, byte v)
{
  kp[k] = v;
  if (v) queue_add(k);
}

byte keyer_next()
{
  byte k;

  for (k = 0; k < 2; k++)
    if (kp[k]) queue_add(k);

  return queue_shift();
}

void keyer_start(byte e)
{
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
  else keyer_state = keyer_idle;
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
  qn = 0;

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

  if (md) send_note(1, d);
  if (mh) send_note(2, h);

  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();
}
