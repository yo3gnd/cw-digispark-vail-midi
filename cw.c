#include <Arduino.h>
#include <avr/io.h>

#define lpb PB1
#ifndef ACTIVE_BUZZER
#define ACTIVE_BUZZER 0
#endif

#if !ACTIVE_BUZZER
extern void buzz_on();
extern void buzz_off();
#endif

static void led_on()
{
#if ACTIVE_BUZZER
  PORTB |= _BV(lpb);
#else
  buzz_on();
#endif
}

static void led_off()
{
#if ACTIVE_BUZZER
  PORTB &= (byte)~_BV(lpb);
#else
  buzz_off();
#endif
}

void led_dit()
{
  led_on();
  delay(60);
  led_off();
  delay(60);
}

void led_dah()
{
  led_on();
  delay(180);
  led_off();
  delay(60);
}

void led_chr_gap()
{
  delay(120);
}

void say_pd()
{
  led_dit();
  led_dah();
  led_dah();
  led_dit();
  led_chr_gap();

  led_dah();
  led_dit();
  led_dit();
}

void say_st()
{
  led_dit();
  led_dit();
  led_dit();
  led_chr_gap();

  led_dah();
}
