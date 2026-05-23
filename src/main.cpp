#define F_CPU 16000000UL

#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <stdio.h>

#define LED_YELLOW PB1
#define LED_RED    PB2

#define BTN_START  PD2
#define BTN_RED    PD3
#define BTN_YELLOW PD4

#define POT_CHANNEL 0

#define OLED_ADDR 0x3C

#define SIGNAL_RED    0
#define SIGNAL_YELLOW 1

#define TOTAL_ROUNDS  5
#define SCORE_LIMIT_MS 600

volatile uint32_t g_ms = 0;

typedef enum
{
    IDLE,
    WAIT_RANDOM,
    SIGNAL_ACTIVE,
    ROUND_RESULT,
    GAME_OVER
} GameState;

GameState state = IDLE;

uint8_t currentSignal = SIGNAL_RED;
uint8_t roundNumber = 0;
uint8_t score = 0;

uint32_t stateStartTime = 0;
uint32_t signalStartTime = 0;
uint32_t waitTime = 0;
uint32_t maxReactionTime = 2000;

uint8_t lastRoundScored = 0;

uint32_t rng_state = 12345;


/* Timer1 interrupt, called every 1 ms. */
ISR(TIMER1_COMPA_vect)
{
    g_ms++;
}


/* Safely reads the global millisecond counter. */
uint32_t uptime_ms(void)
{
    uint32_t value;
    uint8_t old_sreg = SREG;

    cli();
    value = g_ms;
    SREG = old_sreg;

    return value;
}


/* Configures Timer1 in CTC mode for a 1 ms interrupt. */
void timer1_init(void)
{
    TCCR1A = 0;
    TCCR1B = 0;

    TCCR1B |= (1 << WGM12);
    OCR1A = 249;

    TIMSK1 |= (1 << OCIE1A);

    TCCR1B |= (1 << CS11) | (1 << CS10);
}


/* Configures LEDs as outputs and buttons as inputs with internal pull-ups. */
void gpio_init(void)
{
    DDRB |= (1 << LED_YELLOW) | (1 << LED_RED);
    PORTB &= ~((1 << LED_YELLOW) | (1 << LED_RED));

    DDRD &= ~((1 << BTN_START) | (1 << BTN_RED) | (1 << BTN_YELLOW));
    PORTD |= (1 << BTN_START) | (1 << BTN_RED) | (1 << BTN_YELLOW);
}


/* Turns both LEDs off. */
void leds_off(void)
{
    PORTB &= ~((1 << LED_RED) | (1 << LED_YELLOW));
}


/* Turns on the LED selected for the current round. */
void show_signal(uint8_t signal)
{
    leds_off();

    if (signal == SIGNAL_RED)
    {
        PORTB |= (1 << LED_RED);
    }
    else
    {
        PORTB |= (1 << LED_YELLOW);
    }
}


/* Returns 1 when the selected button is pressed. */
uint8_t button_pressed(uint8_t pin)
{
    return (PIND & (1 << pin)) == 0;
}


/* Waits until all buttons are released. */
void wait_buttons_release(void)
{
    while (button_pressed(BTN_START) ||
           button_pressed(BTN_RED) ||
           button_pressed(BTN_YELLOW))
    {
    }
}


/* Initializes the ADC using AVCC as reference. */
void adc_init(void)
{
    ADMUX = (1 << REFS0);

    ADCSRA = (1 << ADEN) |
             (1 << ADPS2) |
             (1 << ADPS1) |
             (1 << ADPS0);
}


/* Reads one ADC channel. */
uint16_t adc_read(uint8_t channel)
{
    ADMUX = (ADMUX & 0xF0) | (channel & 0x0F);

    ADCSRA |= (1 << ADSC);

    while (ADCSRA & (1 << ADSC))
    {
    }

    return ADC;
}


/* Updates the maximum allowed reaction time using the potentiometer value. */
void update_difficulty(void)
{
    uint16_t potValue = adc_read(POT_CHANNEL);

    maxReactionTime = 3000UL - ((uint32_t)potValue * 2200UL) / 1023UL;
}


/* Initializes the TWI/I2C interface at approximately 100 kHz. */
void i2c_init(void)
{
    TWSR = 0;
    TWBR = 72;
    TWCR = (1 << TWEN);
}


/* Sends an I2C START condition. */
void i2c_start(void)
{
    TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);

    while (!(TWCR & (1 << TWINT)))
    {
    }
}


/* Sends an I2C STOP condition. */
void i2c_stop(void)
{
    TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
}


/* Writes one byte on the I2C bus. */
void i2c_write(uint8_t data)
{
    TWDR = data;
    TWCR = (1 << TWINT) | (1 << TWEN);

    while (!(TWCR & (1 << TWINT)))
    {
    }
}


/* Sends a command byte to the SSD1306 display. */
void oled_command(uint8_t cmd)
{
    i2c_start();
    i2c_write((OLED_ADDR << 1) | 0);
    i2c_write(0x00);
    i2c_write(cmd);
    i2c_stop();
}


/* Sends display data to the SSD1306 display. */
void oled_data(uint8_t data)
{
    i2c_start();
    i2c_write((OLED_ADDR << 1) | 0);
    i2c_write(0x40);
    i2c_write(data);
    i2c_stop();
}


/* Sets the OLED cursor position. */
void oled_set_cursor(uint8_t page, uint8_t column)
{
    oled_command(0xB0 + page);
    oled_command(0x00 + (column & 0x0F));
    oled_command(0x10 + (column >> 4));
}


/* Clears the OLED screen. */
void oled_clear(void)
{
    uint8_t page;
    uint8_t col;

    for (page = 0; page < 8; page++)
    {
        oled_set_cursor(page, 0);

        for (col = 0; col < 128; col++)
        {
            oled_data(0x00);
        }
    }
}


/* Initializes the SSD1306 OLED display. */
void oled_init(void)
{
    oled_command(0xAE);
    oled_command(0xD5);
    oled_command(0x80);
    oled_command(0xA8);
    oled_command(0x3F);
    oled_command(0xD3);
    oled_command(0x00);
    oled_command(0x40);
    oled_command(0x8D);
    oled_command(0x14);
    oled_command(0x20);
    oled_command(0x00);
    oled_command(0xA1);
    oled_command(0xC8);
    oled_command(0xDA);
    oled_command(0x12);
    oled_command(0x81);
    oled_command(0xCF);
    oled_command(0xD9);
    oled_command(0xF1);
    oled_command(0xDB);
    oled_command(0x40);
    oled_command(0xA4);
    oled_command(0xA6);
    oled_command(0xAF);

    oled_clear();
}


/* Minimal 5x7 font for the characters used by the game. */
void font_get(char c, uint8_t out[5])
{
    uint8_t i;

    for (i = 0; i < 5; i++)
    {
        out[i] = 0x00;
    }

    switch (c)
    {
        case 'A': out[0]=0x7E; out[1]=0x11; out[2]=0x11; out[3]=0x11; out[4]=0x7E; break;
        case 'C': out[0]=0x3E; out[1]=0x41; out[2]=0x41; out[3]=0x41; out[4]=0x22; break;
        case 'E': out[0]=0x7F; out[1]=0x49; out[2]=0x49; out[3]=0x49; out[4]=0x41; break;
        case 'G': out[0]=0x3E; out[1]=0x41; out[2]=0x49; out[3]=0x49; out[4]=0x7A; break;
        case 'I': out[0]=0x00; out[1]=0x41; out[2]=0x7F; out[3]=0x41; out[4]=0x00; break;
        case 'O': out[0]=0x3E; out[1]=0x41; out[2]=0x41; out[3]=0x41; out[4]=0x3E; break;
        case 'P': out[0]=0x7F; out[1]=0x09; out[2]=0x09; out[3]=0x09; out[4]=0x06; break;
        case 'R': out[0]=0x7F; out[1]=0x09; out[2]=0x19; out[3]=0x29; out[4]=0x46; break;
        case 'S': out[0]=0x46; out[1]=0x49; out[2]=0x49; out[3]=0x49; out[4]=0x31; break;
        case 'T': out[0]=0x01; out[1]=0x01; out[2]=0x7F; out[3]=0x01; out[4]=0x01; break;

        case '0': out[0]=0x3E; out[1]=0x51; out[2]=0x49; out[3]=0x45; out[4]=0x3E; break;
        case '1': out[0]=0x00; out[1]=0x42; out[2]=0x7F; out[3]=0x40; out[4]=0x00; break;
        case '2': out[0]=0x42; out[1]=0x61; out[2]=0x51; out[3]=0x49; out[4]=0x46; break;
        case '3': out[0]=0x21; out[1]=0x41; out[2]=0x45; out[3]=0x4B; out[4]=0x31; break;
        case '4': out[0]=0x18; out[1]=0x14; out[2]=0x12; out[3]=0x7F; out[4]=0x10; break;
        case '5': out[0]=0x27; out[1]=0x45; out[2]=0x45; out[3]=0x45; out[4]=0x39; break;
        case '6': out[0]=0x3C; out[1]=0x4A; out[2]=0x49; out[3]=0x49; out[4]=0x30; break;
        case '7': out[0]=0x01; out[1]=0x71; out[2]=0x09; out[3]=0x05; out[4]=0x03; break;
        case '8': out[0]=0x36; out[1]=0x49; out[2]=0x49; out[3]=0x49; out[4]=0x36; break;
        case '9': out[0]=0x06; out[1]=0x49; out[2]=0x49; out[3]=0x29; out[4]=0x1E; break;

        case '/': out[0]=0x02; out[1]=0x04; out[2]=0x08; out[3]=0x10; out[4]=0x20; break;
        case ' ': out[0]=0x00; out[1]=0x00; out[2]=0x00; out[3]=0x00; out[4]=0x00; break;

        default: break;
    }
}


/* Draws one character on the OLED. */
void oled_char(char c)
{
    uint8_t data[5];
    uint8_t i;

    font_get(c, data);

    for (i = 0; i < 5; i++)
    {
        oled_data(data[i]);
    }

    oled_data(0x00);
}


/* Draws a text string on the OLED. */
void oled_print(const char *s)
{
    while (*s)
    {
        oled_char(*s++);
    }
}


/* Shows the current score on the lower part of the display. */
void oled_show_score_line(uint8_t s)
{
    char buffer[12];

    oled_set_cursor(6, 35);
    oled_print("SCOR ");

    snprintf(buffer, sizeof(buffer), "%u/%u", s, TOTAL_ROUNDS);
    oled_print(buffer);
}


/* Shows the standby screen. */
void oled_show_start(void)
{
    oled_clear();

    oled_set_cursor(2, 49);
    oled_print("START");

    oled_set_cursor(6, 25);
    oled_print("APASA START");
}


/* Shows the score while waiting for the next signal. */
void oled_show_game_status(void)
{
    oled_clear();
    oled_show_score_line(score);
}


/* Shows feedback for a correct answer. */
void oled_show_correct(void)
{
    oled_clear();

    oled_set_cursor(2, 43);
    oled_print("CORECT");

    oled_show_score_line(score);
}


/* Shows feedback for a wrong answer. */
void oled_show_wrong(void)
{
    oled_clear();

    oled_set_cursor(2, 43);
    oled_print("GRESIT");

    oled_show_score_line(score);
}


/* Shows the final score screen. */
void oled_show_score(uint8_t s)
{
    char buffer[12];

    oled_clear();

    oled_set_cursor(2, 35);
    oled_print("SCOR ");

    snprintf(buffer, sizeof(buffer), "%u/%u", s, TOTAL_ROUNDS);
    oled_print(buffer);

    oled_set_cursor(6, 25);
    oled_print("APASA START");
}


/* Simple pseudo-random number generator. */
uint32_t random_next(void)
{
    rng_state = rng_state * 1103515245UL + 12345UL;
    return rng_state;
}


/* Generates a pseudo-random number in the interval [min, max]. */
uint32_t random_range(uint32_t min, uint32_t max)
{
    uint32_t value = random_next();

    value = value >> 16;

    return min + (value % (max - min + 1));
}


/* Prepares a new game round. */
void prepare_next_round(void)
{
    roundNumber++;

    update_difficulty();

    currentSignal = random_range(0, 1);
    waitTime = random_range(1000, 3000);
    stateStartTime = uptime_ms();

    oled_show_game_status();

    state = WAIT_RANDOM;
}


/* Starts a new game session. */
void start_game(void)
{
    roundNumber = 0;
    score = 0;

    oled_show_game_status();

    prepare_next_round();
}


/* Handles the result of the current round. */
void finish_round(uint8_t correctButton, uint32_t reactionTime)
{
    leds_off();

    if (correctButton)
    {
        if (reactionTime < SCORE_LIMIT_MS)
        {
            score++;
            lastRoundScored = 1;
        }
        else
        {
            lastRoundScored = 0;
        }

        oled_show_correct();
    }
    else
    {
        lastRoundScored = 0;
        oled_show_wrong();
    }

    state = ROUND_RESULT;
    stateStartTime = uptime_ms();
}


/* Finishes the game and shows the final score. */
void finish_game(void)
{
    leds_off();
    oled_show_score(score);
    state = GAME_OVER;
}


/* Initializes all hardware modules used by the program. */
void system_init(void)
{
    cli();

    gpio_init();
    adc_init();
    timer1_init();
    i2c_init();

    sei();

    oled_init();

    rng_state = adc_read(POT_CHANNEL) + uptime_ms() + 12345UL;
}


/* Main loop implementing the finite state machine. */
int main(void)
{
    system_init();

    oled_show_start();

    while (1)
    {
        uint32_t now = uptime_ms();

        if (state == IDLE)
        {
            leds_off();

            if (button_pressed(BTN_START))
            {
                uint32_t debounceStart = uptime_ms();

                while (uptime_ms() - debounceStart < 50)
                {
                }

                if (button_pressed(BTN_START))
                {
                    wait_buttons_release();
                    start_game();
                }
            }
        }

        else if (state == WAIT_RANDOM)
        {
            leds_off();

            if (button_pressed(BTN_RED) || button_pressed(BTN_YELLOW))
            {
                finish_round(0, 0);
                wait_buttons_release();
            }

            else if (now - stateStartTime >= waitTime)
            {
                show_signal(currentSignal);
                signalStartTime = uptime_ms();
                state = SIGNAL_ACTIVE;
            }
        }

        else if (state == SIGNAL_ACTIVE)
        {
            uint32_t reactionTime = now - signalStartTime;

            if (reactionTime > maxReactionTime)
            {
                finish_round(0, reactionTime);
            }

            else if (button_pressed(BTN_RED))
            {
                if (currentSignal == SIGNAL_RED)
                {
                    finish_round(1, reactionTime);
                }
                else
                {
                    finish_round(0, reactionTime);
                }

                wait_buttons_release();
            }

            else if (button_pressed(BTN_YELLOW))
            {
                if (currentSignal == SIGNAL_YELLOW)
                {
                    finish_round(1, reactionTime);
                }
                else
                {
                    finish_round(0, reactionTime);
                }

                wait_buttons_release();
            }
        }

        else if (state == ROUND_RESULT)
        {
            if (lastRoundScored)
            {
                PORTB |= (1 << LED_RED) | (1 << LED_YELLOW);
            }
            else
            {
                leds_off();
            }

            if (now - stateStartTime >= 700)
            {
                leds_off();

                if (roundNumber >= TOTAL_ROUNDS)
                {
                    finish_game();
                }
                else
                {
                    prepare_next_round();
                }
            }
        }

        else if (state == GAME_OVER)
        {
            if (button_pressed(BTN_START))
            {
                uint32_t debounceStart = uptime_ms();

                while (uptime_ms() - debounceStart < 50)
                {
                }

                if (button_pressed(BTN_START))
                {
                    wait_buttons_release();
                    start_game();
                }
            }
        }
    }

    return 0;
}
