#include "user.h"
#include "src/usbmidi.h"
#include "cw.h"
#include "keyer.h"
#include <avr/io.h>

#define pin_dit PB2
#define pin_dah PB0
#define pin_out PB1
#define dit0_ms 60
#define db_ms 4
#define boot_scan_ms 1500
#define boot_hold_ms 900
#define startup_delay_ms 300
#define buzz_hz 700
#define buzz_t0_top 183

byte dit_ms;

struct io_s {
  byte straight_mode;
  byte dit_state;
  byte dah_state;
  byte dit_raw;
  byte dah_raw;
  byte straight_down;
  byte straight_output;
  byte keyer_output;
  unsigned long dit_changed_at;
  unsigned long dah_changed_at;
} io;

struct key_s {
  byte state;
  byte pressed[2];
  byte current;
  byte q[elem_q_sz];
  byte q_len;
  unsigned long deadline;
} key;

struct midi_s {
  byte note[midi_q_sz];
  byte vel[midi_q_sz];
  byte head;
  byte len;
  byte rs;
  byte cc;
} midi;

byte gpio_read_dit()
{
  return !(PINB & _BV(pin_dit));
}

byte gpio_read_dah()
{
  return !(PINB & _BV(pin_dah));
}

#if !USER_ACTIVE_BUZZER
extern "C" void buzz_init()
{
  TCCR0B &= (byte)~(_BV(CS02) | _BV(CS01) | _BV(CS00) | _BV(WGM02));
  TCCR0A &= (byte)~(_BV(COM0B1) | _BV(COM0B0) | _BV(WGM00));
  TCCR0A |= _BV(WGM01);
  OCR0A = buzz_t0_top;
  OCR0B = 0;
  TCNT0 = 0;
}

extern "C" void buzz_on()
{
  TCNT0 = 0;
  TCCR0A &= (byte)~_BV(COM0B1);
  TCCR0A |= _BV(COM0B0);
  TCCR0B &= (byte)~(_BV(CS02) | _BV(CS01) | _BV(CS00));
  TCCR0B |= _BV(CS01) | _BV(CS00);
}

extern "C" void buzz_off()
{
  TCCR0B &= (byte)~(_BV(CS02) | _BV(CS01) | _BV(CS00));
  TCCR0A &= (byte)~(_BV(COM0B1) | _BV(COM0B0));
  PORTB &= (byte)~_BV(pin_out);
  TCNT0 = 0;
}
#endif

void set_led(byte v)
{
#if USER_ACTIVE_BUZZER
  if (v) PORTB |= _BV(pin_out);
  else PORTB &= (byte)~_BV(pin_out);
#else
  if (v) buzz_on();
  else buzz_off();
#endif
}

void midi_note(byte n, byte v)
{
  USBMIDI.write(v ? midi_note_on : midi_note_off);
  USBMIDI.write(n);
  USBMIDI.write(v ? midi_vel_on : midi_vel_off);
}

void update_output()
{
  set_led(io.straight_output || io.keyer_output);
}

void send_note(byte n, byte v)
{
  midi_note(n, v);
  USBMIDI.flush();
}

void send_straight(byte v)
{
  io.straight_output = v;
  midi_note(note_straight, v);
  USBMIDI.flush();
  update_output();
}

void mq_add(byte n, byte v)
{
  byte t;

  // usb can stall a bit, note edges wait here
  if (midi.len >= midi_q_sz) return;

  t = midi.head + midi.len;
  if (t >= midi_q_sz) t -= midi_q_sz;

  midi.note[t] = n;
  midi.vel[t] = v;
  midi.len++;
}

void mq_send()
{
  if (!midi.len) return;

  send_note(midi.note[midi.head], midi.vel[midi.head]);
  midi.head++;
  if (midi.head >= midi_q_sz) midi.head = 0;
  midi.len--;
}

void queue_add(byte k)
{
  byte i;

  // keyer queue is smol
  for (i = 0; i < key.q_len; i++)
    if (key.q[i] == k) return;

  if (key.q_len < elem_q_sz) key.q[key.q_len++] = k;
}

byte queue_shift()
{
  byte i, k;

  if (!key.q_len) return no_elem;

  k = key.q[0];
  for (i = 1; i < key.q_len; i++) key.q[i - 1] = key.q[i];
  key.q_len--;
  return k;
}

void keyer_set(byte k, byte v)
{
  key.pressed[k] = v;
  if (v) queue_add(k);
}

byte keyer_next()
{
  byte k;

  // re-add held paddles only at boundaries
  for (k = 0; k < 2; k++)
    if (key.pressed[k]) queue_add(k);

  return queue_shift();
}

void keyer_start(byte e, unsigned long now)
{
  key.current = e;
  key.state = e == elem_dah ? keyer_dah : keyer_dit;
  key.deadline = now + (e == elem_dah ? dit_ms * 3 : dit_ms);
  io.keyer_output = 1;
  update_output();
}

void keyer_tick(unsigned long now)
{
  if (key.state == keyer_idle) {
    byte e = keyer_next();
    if (e != no_elem) keyer_start(e, now);
    return;
  }

  if ((long)(now - key.deadline) < 0) return;

  if (key.state == keyer_dit || key.state == keyer_dah) {
    io.keyer_output = 0;
    update_output();
    key.state = keyer_gap;
    key.deadline = now + dit_ms;
    return;
  }

  byte e = keyer_next();
  if (e != no_elem) keyer_start(e, now);
  else {
    key.state = keyer_idle;
    key.current = no_elem;
  }
}

void scan_inputs(unsigned long now, byte *edge_dit, byte *edge_dah)
{
  byte d = gpio_read_dit();
  byte h = gpio_read_dah();

  *edge_dit = 0;
  *edge_dah = 0;

  // make the contacts calm down first
  if (d != io.dit_raw) {
    io.dit_raw = d;
    io.dit_changed_at = now;
  }

  if (h != io.dah_raw) {
    io.dah_raw = h;
    io.dah_changed_at = now;
  }

  if (io.dit_raw != io.dit_state && (long)(now - io.dit_changed_at) >= db_ms) {
    io.dit_state = io.dit_raw;
    *edge_dit = 1;
  }

  if (io.dah_raw != io.dah_state && (long)(now - io.dah_changed_at) >= db_ms) {
    io.dah_state = io.dah_raw;
    *edge_dah = 1;
  }
}

void run_straight()
{
  byte k = io.dit_state || io.dah_state;

  // straight mode is dumb on purpose
  if (k != io.straight_down) {
    io.straight_down = k;

    send_straight(k);
  }
}

void run_paddle(unsigned long now, byte edge_dit, byte edge_dah)
{
  if (edge_dit) keyer_set(elem_dit, io.dit_state);
  if (edge_dah) keyer_set(elem_dah, io.dah_state);

  keyer_tick(now);
}

void do_local(unsigned long now, byte edge_dit, byte edge_dah)
{
  // local keyer first, usb later
  if (io.straight_mode) run_straight();
  else run_paddle(now, edge_dit, edge_dah);
}

void usb_byte(byte b)
{
  if (b & 0x80) {
    midi.rs = b;
    midi.cc = no_elem;
    return;
  }

  if ((midi.rs & 0xf0) != 0xb0) return;

  if (midi.cc == no_elem) {
    midi.cc = b;
    return;
  }

  if (midi.cc != 1) {
    midi.cc = no_elem;
    return;
  }

  midi.cc = no_elem;
  if (b < 20) b = 20;
  else if (b > 120) b = 120;
  dit_ms = b << 1;

  if (key.state == keyer_gap) key.deadline = millis() + dit_ms;
}

void usb_drain()
{
  USBMIDI.poll();
  while (USBMIDI.available()) usb_byte(USBMIDI.read());
}

void usb_paddle(byte edge_dit, byte edge_dah)
{
  if (edge_dit) mq_add(note_dit, io.dit_state);
  if (edge_dah) mq_add(note_dah, io.dah_state);

  mq_send();
}

void do_usb(byte edge_dit, byte edge_dah)
{
  if (!io.straight_mode) usb_paddle(edge_dit, edge_dah);
  usb_drain();
}

void setup_pins()
{
  DDRB &= (byte)~(_BV(pin_dit) | _BV(pin_dah));
  PORTB |= _BV(pin_dit) | _BV(pin_dah);
  DDRB |= _BV(pin_out);
#if !USER_ACTIVE_BUZZER
  buzz_init();
#endif
}

void detect_straight()
{
#if USER_DEFAULT_PADDLE
  unsigned long boot_start = millis();
  unsigned long held_since = 0;

  while (millis() - boot_start < boot_scan_ms) {
    usb_drain();

    if (gpio_read_dit() || gpio_read_dah()) {
      if (!held_since) held_since = millis();

      if (millis() - held_since > boot_hold_ms) {
        io.straight_mode = 1;
        break;
      }
    } else held_since = 0;
  }
#else
  io.straight_mode = 1;
#endif
}

void seed_state()
{
  dit_ms = dit0_ms;
  io.dit_state = gpio_read_dit();
  io.dah_state = gpio_read_dah();
  io.dit_raw = io.dit_state;
  io.dah_raw = io.dah_state;
  io.straight_down = io.dit_state || io.dah_state;
  key.pressed[elem_dit] = io.dit_state;
  key.pressed[elem_dah] = io.dah_state;
  key.current = no_elem;
  key.q_len = 0;
  io.dit_changed_at = millis();
  io.dah_changed_at = io.dit_changed_at;
}

void startup_blink()
{
  PORTB &= (byte)~_BV(pin_out);
  delay(startup_delay_ms);
  if (io.straight_mode) say_st();
  else say_pd();
  update_output();
}

void setup()
{
  setup_pins();
  detect_straight();
  seed_state();
  startup_blink();
}

void loop()
{
  unsigned long now = millis();
  byte edge_dit = 0;
  byte edge_dah = 0;

  scan_inputs(now, &edge_dit, &edge_dah);
  do_local(now, edge_dit, edge_dah);
  do_usb(edge_dit, edge_dah);
}
