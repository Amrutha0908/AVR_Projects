#include <avr/io.h>
#include <util/delay.h>
#include <stdlib.h>
#include <stdio.h>
#define WIDTH 32
#define HEIGHT 8
#define CS PB2
#define DIN PB3
#define CLK PB5
typedef struct 
{ 
    uint8_t x, y; 
} Point;

#define MAX_SNAKE 64

Point snake[MAX_SNAKE];
uint8_t snake_len = 4;
Point food;

typedef enum { UP, DOWN, LEFT, RIGHT } Direction;
Direction snake_dir = RIGHT;  // initial direction

// =================== SPI Functions ===================
void spi_init() {
    
    DDRB |= (1 << CS) | (1 << DIN) | (1 << CLK);
}
void spi_send(uint8_t data) {
   
    for (int i = 7; i >= 0; i--) {
        if (data & (1 << i)) // If data is 1 DIN is 1
            PORTB |= (1 << DIN);
        else
        
            PORTB &= ~(1 << DIN); 
        
        PORTB |= (1 << CLK);
        
        PORTB &= ~(1 << CLK);
    }
}
void max7219_send_all(uint8_t addr, uint8_t d1, uint8_t d2, uint8_t d3, uint8_t d4) {
   
    PORTB &= ~(1 << CS);
   
    spi_send(addr); spi_send(d1);
    spi_send(addr); spi_send(d2);
    spi_send(addr); spi_send(d3);
    spi_send(addr); spi_send(d4);

    PORTB |= (1 << CS);
}
void max7219_init() {
    max7219_send_all(0x00, 0, 0, 0, 0);
    max7219_send_all(0x0A, 3, 3, 3, 3);  // brightness
    max7219_send_all(0x0B, 7, 7, 7, 7);  // scan limit
    max7219_send_all(0x0C, 1, 1, 1, 1);  // normal mode
    max7219_send_all(0x0F, 0, 0, 0, 0);  // test off
}
void clear_display() {
    for (int r = 1; r <= 8; r++) {
        max7219_send_all(r, 0, 0, 0, 0);
    }
}
void draw_snake_food() {
    uint32_t frame[8] = {0};
    for (int i = 0; i < snake_len; i++) {
        frame[snake[i].y] |= (1UL << (31 - snake[i].x));
    }
    frame[food.y] |= (1UL << (31 - food.x));

    for (int r = 0; r < 8; r++) {
        uint32_t row = frame[r];
        uint8_t d1 = (row >> 24) & 0xFF,
                d2 = (row >> 16) & 0xFF,
                d3 = (row >> 8) & 0xFF,
                d4 = row & 0xFF;
        max7219_send_all(r + 1, d1, d2, d3, d4);
    }
}

// =================== Snake Functions ===================
void place_food() {
    uint8_t valid = 0;
    while (!valid) {
        food.x = rand() % WIDTH;
        food.y = rand() % HEIGHT;
        valid = 1;
        for (int i = 0; i < snake_len; i++) {
            if (snake[i].x == food.x && snake[i].y == food.y) {
                valid = 0;
                break;
            }
        }
    }
}

void move_snake() {
    Point next = snake[0];

    switch (snake_dir) {
        case UP:    if (next.y > 0) next.y--; break;
        case DOWN:  if (next.y < HEIGHT - 1) next.y++; break;
        case LEFT:  if (next.x > 0) next.x--; break;
        case RIGHT: if (next.x < WIDTH - 1) next.x++; break;
    }

    // shift body
    for (int i = snake_len - 1; i > 0; i--) {
        snake[i] = snake[i - 1];
    }
    snake[0] = next;

    // eat food
    if (next.x == food.x && next.y == food.y && snake_len < MAX_SNAKE) {
        snake[snake_len] = snake[snake_len - 1];
        snake_len++;
        place_food();
    }
}

// =================== UART Functions ===================
void uart_init(unsigned int ubrr) {
    UBRR0H = (unsigned char)(ubrr >> 8);
    UBRR0L = (unsigned char)ubrr;
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);   // enable RX and TX
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00); // 8 data, 1 stop
}

void uart_send(unsigned char data) {
    while (!(UCSR0A & (1 << UDRE0)));
    UDR0 = data;
}

void uart_send_string(const char *s) {
    while (*s) {
        uart_send(*s++);
    }
}

unsigned char uart_receive(void) {
    while (!(UCSR0A & (1 << RXC0)));
    return UDR0;
}

// =================== Input Handler ===================
void handle_input(void) {
    if (UCSR0A & (1 << RXC0)) {
        char c = UDR0;
        switch (c) {
            case 'U': 
            case 'u': snake_dir = UP; break;
            case 'D':
            case 'd': snake_dir = DOWN; break;
            case 'L':
            case 'l': snake_dir = LEFT; break;
            case 'R':
            case 'r': snake_dir = RIGHT; break;
        }
    }
}

// =================== Main ===================
int main(void) {
    spi_init();
    max7219_init();
    uart_init(103); // 9600 baud at 16MHz

    srand(1);
    for (int i = 0; i < snake_len; i++) {
        snake[i] = (Point){i, 0};
    }
    place_food();
    while (1) {
        handle_input();
        clear_display();
        draw_snake_food();
        _delay_ms(150);
        move_snake();
    }
}