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
byte queue_head;
byte queue_next;
byte queue_len;
byte dit_mem;
byte dah_mem;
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
  if (queue_len && queue_head == k) return;
  if (queue_len > 1 && queue_next == k) return;

  if (!queue_len) queue_head = k;
  else if (queue_len == 1) queue_next = k;
  else return;

  queue_len++;
}

byte queue_shift()
{
  byte k;

  if (!queue_len) return 255;

  k = queue_head;
  queue_len--;
  if (queue_len) queue_head = queue_next;
  return k;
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
    if (dit_mem) queue_add(0);
    if (dah_mem) queue_add(1);

    byte e = queue_shift();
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

  if (dit_mem) queue_add(0);
  if (dah_mem) queue_add(1);

  byte e = queue_shift();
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
  dit_mem = dd;
  dah_mem = hd;

  PORTB &= (byte)~_BV(lpb);
  delay(300);
  if (sm) say_st();
  else say_pd();
  update_output();
}

void loop()
{
  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();

  byte d = gpio_read_dit();
  byte h = gpio_read_dah();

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

    send_note(1, d);
    dit_mem = d;
    if (d) queue_add(0);
  }

  if (h != hd) {
    hd = h;

    send_note(2, h);
    dah_mem = h;
    if (h) queue_add(1);
  }

  keyer_tick();
}
