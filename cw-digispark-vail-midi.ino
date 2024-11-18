#include "src/usbmidi.h"
#include "cw.h"
#include "keyer.h"
#include <avr/io.h>

#define pin_dit PB2
#define pin_dah PB0
#define pin_out PB1
#define dit_ms 60
#define db_ms 4

byte straight_mode;
byte dit_state;
byte dah_state;
byte dit_raw;
byte dah_raw;
byte straight_down;
byte straight_output;
byte keyer_output;
byte keyer_state;
byte paddle_pressed[2];
byte current_elem;
byte elem_q[elem_q_sz];
byte elem_q_len;
byte midi_note_q[midi_q_sz];
byte midi_vel_q[midi_q_sz];
byte midi_q_head;
byte midi_q_len;
unsigned long dit_changed_at;
unsigned long dah_changed_at;
unsigned long elem_deadline;

byte gpio_read_dit()
{
  return !(PINB & _BV(pin_dit));
}

byte gpio_read_dah()
{
  return !(PINB & _BV(pin_dah));
}

void set_led(byte v)
{
  if (v) PORTB |= _BV(pin_out);
  else PORTB &= (byte)~_BV(pin_out);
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
  midi_note(note_straight, v);
  USBMIDI.flush();
  update_output();
}

void mq_add(byte n, byte v)
{
  byte t;

  // usb can stall a bit, note edges wait here
  if (midi_q_len >= midi_q_sz) return;

  t = midi_q_head + midi_q_len;
  if (t >= midi_q_sz) t -= midi_q_sz;

  midi_note_q[t] = n;
  midi_vel_q[t] = v;
  midi_q_len++;
}

void mq_send()
{
  if (!midi_q_len) return;

  send_note(midi_note_q[midi_q_head], midi_vel_q[midi_q_head]);
  midi_q_head++;
  if (midi_q_head >= midi_q_sz) midi_q_head = 0;
  midi_q_len--;
}

void queue_add(byte k)
{
  byte i;

  // keyer queue is smol
  for (i = 0; i < elem_q_len; i++)
    if (elem_q[i] == k) return;

  if (elem_q_len < elem_q_sz) elem_q[elem_q_len++] = k;
}

byte queue_shift()
{
  byte i, k;

  if (!elem_q_len) return no_elem;

  k = elem_q[0];
  for (i = 1; i < elem_q_len; i++) elem_q[i - 1] = elem_q[i];
  elem_q_len--;
  return k;
}

void keyer_set(byte k, byte v)
{
  paddle_pressed[k] = v;
  if (v) queue_add(k);
}

byte keyer_next()
{
  byte k;

  // re-add held paddles only at boundaries
  for (k = 0; k < 2; k++)
    if (paddle_pressed[k]) queue_add(k);

  return queue_shift();
}

void keyer_start(byte e, unsigned long now)
{
  current_elem = e;
  keyer_state = e == elem_dah ? keyer_dah : keyer_dit;
  elem_deadline = now + (e == elem_dah ? dit_ms * 3 : dit_ms);
  keyer_output = 1;
  update_output();
}

void keyer_tick(unsigned long now)
{
  if (keyer_state == keyer_idle) {
    byte e = keyer_next();
    if (e != no_elem) keyer_start(e, now);
    return;
  }

  if ((long)(now - elem_deadline) < 0) return;

  if (keyer_state == keyer_dit || keyer_state == keyer_dah) {
    keyer_output = 0;
    update_output();
    keyer_state = keyer_gap;
    elem_deadline = now + dit_ms;
    return;
  }

  byte e = keyer_next();
  if (e != no_elem) keyer_start(e, now);
  else {
    keyer_state = keyer_idle;
    current_elem = no_elem;
  }
}

void scan_inputs(unsigned long now, byte *md, byte *mh)
{
  byte d = gpio_read_dit();
  byte h = gpio_read_dah();

  *md = 0;
  *mh = 0;

  // make the contacts calm down first
  if (d != dit_raw) {
    dit_raw = d;
    dit_changed_at = now;
  }

  if (h != dah_raw) {
    dah_raw = h;
    dah_changed_at = now;
  }

  if (dit_raw != dit_state && (long)(now - dit_changed_at) >= db_ms) {
    dit_state = dit_raw;
    *md = 1;
  }

  if (dah_raw != dah_state && (long)(now - dah_changed_at) >= db_ms) {
    dah_state = dah_raw;
    *mh = 1;
  }
}

void setup()
{
  DDRB &= (byte)~(_BV(pin_dit) | _BV(pin_dah));
  PORTB |= _BV(pin_dit) | _BV(pin_dah);
  DDRB |= _BV(pin_out);

  unsigned long boot_start = millis();
  unsigned long held_since = 0;

  while (millis() - boot_start < 1500) {
    USBMIDI.poll();
    while (USBMIDI.available()) USBMIDI.read();

    if (gpio_read_dit() || gpio_read_dah()) {
      if (!held_since) held_since = millis();

      if (millis() - held_since > 900) {
        straight_mode = 1;
        break;
      }
    } else held_since = 0;
  }

  dit_state = gpio_read_dit();
  dah_state = gpio_read_dah();
  dit_raw = dit_state;
  dah_raw = dah_state;
  straight_down = dit_state || dah_state;
  paddle_pressed[elem_dit] = dit_state;
  paddle_pressed[elem_dah] = dah_state;
  current_elem = no_elem;
  elem_q_len = 0;
  dit_changed_at = millis();
  dah_changed_at = dit_changed_at;

  PORTB &= (byte)~_BV(pin_out);
  delay(300);
  if (straight_mode) say_st();
  else say_pd();
  update_output();
}

void loop()
{
  unsigned long now = millis();
  byte md = 0;
  byte mh = 0;

  scan_inputs(now, &md, &mh);

  if (straight_mode) {
    byte k = dit_state || dah_state;

    // straight mode is dumb on purpose
    if (k != straight_down) {
      straight_down = k;

      send_straight(k);
    }

    return;
  }

  if (md) keyer_set(elem_dit, dit_state);
  if (mh) keyer_set(elem_dah, dah_state);

  // local keyer first, usb later
  keyer_tick(now);

  if (md) mq_add(note_dit, dit_state);
  if (mh) mq_add(note_dah, dah_state);

  mq_send();

  USBMIDI.poll();
  while (USBMIDI.available()) USBMIDI.read();
}
