/**
 * nano_toggle.ino
 * ATmega328P raw register version.
 * External push-button on D2 (PD2), other leg to GND, internal pull-up enabled.
 * Onboard LED on D13 (PB5).
 * UART0 at 9600 baud, matching the STM32's USART1 config (PA9/PA10, BRR=1667).
 * TX (D1) goes through a 1k/2k voltage divider before reaching the STM32's RX pin.
 * RX (D0) is wired directly from the STM32's TX pin.
 * GND is shared with the STM32.
 */

#include <avr/io.h>

#define CMD_TOGGLE_LED   0xA5   // "toggle your indicator LED"
#define CMD_TOGGLE_MODE  0x5A   // "toggle your mode too"

#define HOLD_THRESHOLD_MS  3000UL
#define DEBOUNCE_MS        50UL

typedef enum {
  MODE_RECEIVER = 0,
  MODE_TRANSMITTER
} DeviceMode_t;

DeviceMode_t currentMode;

bool buttonWasPressed = false;
unsigned long pressStartTime = 0;
bool holdHandled = false;

/* ---------------- UART0 (raw registers) ---------------- */
void uartInit(void){
  uint16_t ubrr = 103; // 9600 baud @ 16MHz, U2X0=0: UBRR = F_CPU/(16*baud)-1
  UBRR0H = (uint8_t)(ubrr >> 8);
  UBRR0L = (uint8_t)ubrr;
  UCSR0B = (1 << RXEN0) | (1 << TXEN0);         // enable RX and TX
  UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);       // 8 data bits, 1 stop bit, no parity
}

uint8_t uartAvailable(void){
  return (UCSR0A & (1 << RXC0));
}

uint8_t uartRead(void){
  return UDR0;
}

void uartWrite(uint8_t data){
  while (!(UCSR0A & (1 << UDRE0)));
  UDR0 = data;
}

/* ---------------- Button on PD2 (D2), active-low, internal pull-up ---------------- */
void buttonInit(void){
  DDRD  &= ~(1 << PD2); // input
  PORTD |=  (1 << PD2); // enable internal pull-up
}

bool isButtonPressed(void){
  return ((PIND & (1 << PD2)) == 0);
}

/* ---------------- Onboard LED on PB5 (D13) ---------------- */
void ledInit(void){
  DDRB |= (1 << PB5); // output
}

void ledOn(void){
  PORTB |= (1 << PB5);
}

void ledOff(void){
  PORTB &= ~(1 << PB5);
}

void ledToggle(void){
  PORTB ^= (1 << PB5);
}

void applyModeToLed(DeviceMode_t mode){
  if (mode == MODE_TRANSMITTER){
    ledOn();
  } else {
    ledOff();
  }
}

/*
 announceTransmitterMode
 BLINKS THE ONBOARD LED TWICE (500ms ON / 500ms OFF EACH) THEN LEAVES IT SOLID ON
 CALLED ONLY WHEN THIS BOARD NEWLY BECOMES THE TRANSMITTER
 */
void announceTransmitterMode(void){
  for (uint8_t i = 0; i < 2; i++){
    ledOn();
    delay(500);
    ledOff();
    delay(500);
  }
  ledOn();
}

void setup(void){
  uartInit();
  buttonInit();
  ledInit();

  // Default: Nano boots as RECEIVER (complementary to STM32's TRANSMITTER default).
  currentMode = MODE_RECEIVER;
  applyModeToLed(currentMode);
}

void loop(void){

  /* ---- Handle incoming command from the STM32 ---- */
  if (uartAvailable()){
    uint8_t received = uartRead();
    if (received == CMD_TOGGLE_LED){
      ledToggle();
    } else if (received == CMD_TOGGLE_MODE){
      // ONLY THE TRANSMITTER INITIATES A MODE SWITCH; WE JUST FOLLOW
      currentMode = (currentMode == MODE_RECEIVER) ? MODE_TRANSMITTER : MODE_RECEIVER;
      if (currentMode == MODE_TRANSMITTER){
        announceTransmitterMode();
      } else {
        applyModeToLed(currentMode);
      }
    }
  }

  /* ---- Local button state machine ---- */
  bool pressed = isButtonPressed();

  if (pressed && !buttonWasPressed){
    pressStartTime = millis();
    holdHandled = false;
  }

  // ONLY THE TRANSMITTER MAY INITIATE A MODE SWITCH FROM ITS OWN BUTTON
  if (currentMode == MODE_TRANSMITTER){
    if (pressed && buttonWasPressed && !holdHandled){
      if ((millis() - pressStartTime) >= HOLD_THRESHOLD_MS){
        currentMode = MODE_RECEIVER;
        applyModeToLed(currentMode);
        uartWrite(CMD_TOGGLE_MODE);
        holdHandled = true;
      }
    }
  }

  if (!pressed && buttonWasPressed){
    unsigned long heldFor = millis() - pressStartTime;
    if (!holdHandled && heldFor >= DEBOUNCE_MS){
      if (currentMode == MODE_TRANSMITTER){
        uartWrite(CMD_TOGGLE_LED);
      }
    }
  }

  buttonWasPressed = pressed;
}