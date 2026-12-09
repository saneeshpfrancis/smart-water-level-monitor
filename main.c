/*
 * Smart Water Level Monitor V1.0 - firmware for ATmega328P-AU (internal 8 MHz RC, 5 V)
 *
 * Fuses (avrdude):  lfuse=0xE2 hfuse=0xD9 efuse=0xFD   (8 MHz internal, no CKDIV8, BOD 2.7 V, SPI enabled)
 *
 * Hardware map (matches PCB netlist):
 *   PC0..PC5  ADC0..ADC5   level electrodes 1..6 (1 = lowest)
 *   PD0       COM_DRV      common electrode drive (via 4.7k)
 *   PD1       BIAS         bias rail for the 470k bias resistors
 *   PD2..PD7  LED1..LED6   -> ULN2003 IN1..IN6
 *   PB0       BUZZER       -> ULN2003 IN7
 *   PB1       DONE         -> TPL5110 DONE (through 10k/20k divider) : rising edge = power me off
 *   PB2       MODE_CONT    input, pull-up; LOW = mode switch in CONT position
 *
 * Measurement (AC excitation, charge balanced):
 *   phase A: COM=5V, BIAS=0V  -> wet electrode reads high,  dry reads ~0
 *   phase B: COM=0V, BIAS=5V  -> wet electrode reads low,   dry reads ~5V
 *   score = A + (1023 - B)   (0..2046).  wet  <=> score above threshold (with hysteresis)
 *   COM and BIAS return to high-Z after every measurement, so there is no standing DC across the probes.
 *
 * Behaviour (assumptions are marked ASSUMPTION - confirm against your requirement document):
 *   CONT          : measure every 250 ms forever, bar-graph LEDs, buzzer alarm while FULL.
 *   MANUAL/INTERVAL: wake -> measure -> show for DISPLAY_MS -> LEDs off -> pulse DONE (TPL5110 removes power).
 *                   If power does not drop within 1 s (e.g. switch moved to CONT) the loop simply continues.
 */
#include <avr/io.h>
#include <avr/wdt.h>
#include <util/delay.h>
#include <stdint.h>

#define N_CH            6
#define DISPLAY_MS      10000UL      /* ASSUMPTION: 10 s display window after each wake-up */
#define SAMPLE_MS       250
#define SETTLE_MS       10           /* RC settling of 10 nF filter with ~82 k source impedance (tau ~0.8 ms) */
#define WET_ON          500          /* score >= -> wet   (A + (1023-B)); wet 50 k water ~1500, dry ~0 */
#define WET_OFF         350          /* score <  -> dry   (hysteresis) */
#define CONFIRM         2            /* consecutive agreeing samples before a channel changes state */

static uint8_t wet[N_CH];
static uint8_t cnt[N_CH];

static void adc_init(void)
{
    ADMUX  = (1 << REFS0);                                   /* AVcc reference (ratiometric) */
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1);      /* /64 -> 125 kHz */
    DIDR0  = 0x3F;                                           /* disable digital input buffers on PC0..PC5 */
}

static uint16_t adc_read(uint8_t ch)
{
    ADMUX = (1 << REFS0) | (ch & 0x07);
    ADCSRA |= (1 << ADSC); while (ADCSRA & (1 << ADSC)) { }  /* dummy conversion after mux change */
    ADCSRA |= (1 << ADSC); while (ADCSRA & (1 << ADSC)) { }
    return ADC;
}

static void excite_release(void)      { DDRD &= ~((1 << PD0) | (1 << PD1)); PORTD &= ~((1 << PD0) | (1 << PD1)); }

static void excite_phase(uint8_t a)
{
    /* a=1: COM high, BIAS low ; a=0: COM low, BIAS high.  Both are driven outputs. */
    if (a) { PORTD = (PORTD & ~(1 << PD1)) | (1 << PD0); }
    else   { PORTD = (PORTD & ~(1 << PD0)) | (1 << PD1); }
    DDRD |= (1 << PD0) | (1 << PD1);
}

static void measure(void)
{
    uint16_t A[N_CH], B[N_CH];
    excite_phase(1); _delay_ms(SETTLE_MS);
    for (uint8_t i = 0; i < N_CH; i++) A[i] = adc_read(i);
    excite_phase(0); _delay_ms(SETTLE_MS);
    for (uint8_t i = 0; i < N_CH; i++) B[i] = adc_read(i);
    excite_release();

    for (uint8_t i = 0; i < N_CH; i++) {
        uint16_t score = A[i] + (1023 - B[i]);
        uint8_t want = wet[i] ? (score >= WET_OFF) : (score >= WET_ON);
        if (want == wet[i]) { cnt[i] = 0; }
        else if (++cnt[i] >= CONFIRM) { wet[i] = want; cnt[i] = 0; }
    }
}

/* level = number of consecutive wet electrodes counted from the bottom (conservative if a probe is bridged/dry) */
static uint8_t level(void)
{
    uint8_t l = 0;
    while (l < N_CH && wet[l]) l++;
    return l;
}

static void leds(uint8_t lvl)
{
    uint8_t m = 0;
    for (uint8_t i = 0; i < lvl; i++) m |= (1 << (PD2 + i));  /* bar graph: LED1..LEDlvl on */
    PORTD = (PORTD & ~0xFC) | m;
}

static void beep(uint8_t n)
{
    while (n--) { PORTB |= (1 << PB0); _delay_ms(120); PORTB &= ~(1 << PB0); _delay_ms(120); }
}

static inline uint8_t mode_cont(void) { return !(PINB & (1 << PB2)); }

int main(void)
{
    wdt_disable();
    DDRD  |= 0xFC;                       /* LED outputs PD2..PD7, low */
    PORTD &= ~0xFF;
    DDRB  |= (1 << PB0) | (1 << PB1);    /* buzzer, DONE outputs, low */
    PORTB &= ~((1 << PB0) | (1 << PB1));
    DDRB  &= ~(1 << PB2); PORTB |= (1 << PB2);   /* MODE_CONT pull-up */
    adc_init();

    /* prime the debounce state with a fresh measurement */
    for (uint8_t k = 0; k < CONFIRM + 1; k++) measure();

    uint8_t first = 1, last_full = 0;
    uint32_t shown = 0;
    for (;;) {
        measure();
        uint8_t lvl = level();
        leds(lvl);

        if (lvl == N_CH) {                           /* FULL alarm: 3 beeps on entering FULL, then every ~10 s */
            if (!last_full || (shown % 40) == 0) beep(3);
            last_full = 1;
        } else {
            last_full = 0;
            if (first && lvl == 0) beep(2);          /* ASSUMPTION: two chirps when tank is empty/LOW at wake-up */
        }
        first = 0;

        _delay_ms(SAMPLE_MS);
        shown++;

        if (mode_cont()) { shown = 0; continue; }    /* CONT: never request shutdown */

        if (shown * (uint32_t)SAMPLE_MS >= DISPLAY_MS) {
            leds(0);
            PORTB |= (1 << PB1);                     /* DONE rising edge -> TPL5110 turns the MOSFET off */
            _delay_ms(50);
            PORTB &= ~(1 << PB1);
            _delay_ms(1000);                         /* if we are still alive the switch is probably in CONT */
            shown = 0; first = 1;
        }
    }
}
