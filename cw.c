#include <Arduino.h>
#include <avr/io.h>

#define lpb PB1

static void led_on()
{
  PORTB |= _BV(lpb);
}

static void led_off()
{
  PORTB &= (byte)~_BV(lpb);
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
