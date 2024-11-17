#include "src/usbmidi.h"
#include "cw.h"
#include "keyer.h"
#include <avr/io.h>

#define dpb PB2
#define hpb PB0
#define lpb PB1
#define dit_ms 60
#define db_ms 4

byte sm;
byte dd;
byte hd;
byte rd;
byte rh;
byte kd;
byte straight_output;
byte keyer_output;
byte keyer_state;
byte kp[2];
byte ke;
byte q[4];
byte qn;
byte mn[8];
byte mv[8];
byte mi;
byte mq;
unsigned long dt;
unsigned long ht;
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

void keyer_start(byte e, unsigned long now)
{
  ke = e;
  keyer_state = e ? keyer_dah : keyer_dit;
  et = now + (e ? dit_ms * 3 : dit_ms);
  keyer_output = 1;
  update_output();
}

void keyer_tick(unsigned long now)
{
  if (keyer_state == keyer_idle) {
    byte e = keyer_next();
    if (e != 255) keyer_start(e, now);
    return;
  }

  if ((long)(now - et) < 0) return;

  if (keyer_state == keyer_dit || keyer_state == keyer_dah) {
    keyer_output = 0;
    update_output();
    keyer_state = keyer_gap;
    et = now + dit_ms;
    return;
  }

  byte e = keyer_next();
  if (e != 255) keyer_start(e, now);
  else {
    keyer_state = keyer_idle;
    ke = 255;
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
  rd = dd;
  rh = hd;
  kd = dd || hd;
  kp[0] = dd;
  kp[1] = hd;
  ke = 255;
  qn = 0;
  dt = millis();
  ht = dt;

  PORTB &= (byte)~_BV(lpb);
  delay(300);
  if (sm) say_st();
  else say_pd();
  update_output();
}

void loop()
{
  unsigned long now = millis();
  byte d = gpio_read_dit();
  byte h = gpio_read_dah();
  byte md = 0;
  byte mh = 0;

  if (d != rd) {
    rd = d;
    dt = now;
  }

  if (h != rh) {
    rh = h;
    ht = now;
  }

  if (rd != dd && (long)(now - dt) >= db_ms) {
    dd = rd;
    md = 1;
  }

  if (rh != hd && (long)(now - ht) >= db_ms) {
    hd = rh;
    mh = 1;
  }

  if (sm) {
    byte k = dd || hd;

    if (k != kd) {
      kd = k;

      send_straight(k);
    }

    return;
  }

  if (md) keyer_set(0, dd);
  if (mh) keyer_set(1, hd);

  keyer_tick(now);

  if (md) mq_add(1, dd);
  if (mh) mq_add(2, hd);

  mq_send();

  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();
}
