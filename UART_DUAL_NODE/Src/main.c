#include <stdint.h>
#include <stdbool.h>
#include "stm32fxx.h"
void configureLD2(void);

#if !defined(__SOFT_FP__) && defined(__ARM_FP)
  #warning "FPU is not initialized, but the project is compiling for an FPU. Please initialize the FPU before use."
#endif

#define HOLD_THRESHOLD_MS   3000u
#define DEBOUNCE_MS         50u

typedef enum {
    MODE_RECEIVER = 0,
    MODE_TRANSMITTER
} DeviceMode_t;

// Millisecond tick, incremented in SysTick_Handler
static volatile uint32_t g_millis = 0;

/*
 INIT CLOCKS
 ALL CLOCKS REQUIRED ARE INITIALIZED HERE
 */
void initClocks(void){
	RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
	RCC_AHB1ENR |= RCC_AHB1ENR_GPIOCEN;
	RCC_APB2ENR |= RCC_APB2ENR_USART1EN;
}

/*
 CONFIG PINMODE
 CONFIGURE MDOES OF PIN
 */
void configPinMode(void){

	// CLEAR PA9 AND PA10
	GPIOA_MODER &= ~((3u << 18) | (3u << 20));

	// SET PA9 AND PA10 TO AF
	GPIOA_MODER |= ((2u << 18) | (2u << 20));

}

/*
 setAF
 CONFIGURE ALTERNATE FUNCTION
 */
void setAF(void){
	// RESET ALTERNATE FUNCTION
	// AF[1] IS THE ALTERNATE FUNCTION HIGH REGISTER
	// CLEAR PA9 AND PA10
	GPIOA_AFR1 &= ~((15u << 4) | (15u << 8));

	//SET ALTERNATE FUNCTION
	// SET PA9 AND PA10 AS AF
	GPIOA_AFR1 |= ((7u << 4) | (7u << 8));
}

/*
 configureUartPins
 CONFIGURES REQUIRED PINS TO BE USED AS UART PINS
 */

void configUart1Pins(void){

	// SET PIN MODE TO ALTERNATE FUNCTION
	configPinMode();

	// SET ALTERNATE FUNCTION TO BE UART1
	setAF();
}

/*
 configureUART1
 configures UART1 RELATED REGISTERS TO SET UP PERIPHERAL
 */
void configureUART1(void){
	USART1_CR1 &= ~( USART1_CR1_OVER8    // Clear OVER8 to use Oversampling by 16 (Bit 15)
	                | USART1_CR1_UE       // Clear UE to keep USART disabled for now (Bit 13)
	                | USART1_CR1_M        // Clear M for 1 Start bit, 8 Data bits (Bit 12)
	                | (0x1F << 4)        // Clear standard interrupts (PEIE, TXEIE, TCIE, RXNEIE, IDLEIE at Bits 4-8)
	                | USART1_CR1_TE       // Disable Transmitter (Bit 3)
	                | USART1_CR1_RE       // Disable Receiver (Bit 2)
	                );

	USART1_CR2 &= ~( USART1_CR2_LBDIE
	                | USART1_CR2_CLKEN
	                | USART1_CR2_STOP
	                | USART1_CR2_LINEN
	               );

	USART1_CR3 &= ~( USART1_CR3_EIE
					| (0x7F << 3)
					| USART1_CR3_IREN
			        );

	USART1_CR3 |= USART1_CR3_ONEBIT;

	// Change from 139 (for 115200) to 1667 (for 9600)
	USART1_BRR = 1667;

	//ENABLE UART
	USART1_CR1 |= ( USART1_CR1_UE   // ENABLE UART1
	              | USART1_CR1_RE   // ENABLE RECEIVER
	              | USART1_CR1_TE   // ENABLE TRANSMITTER
	              );
}

/*
 *receiveUART
 THIS FUNCTION READS A BYTE OF DATA FROM RECEIVE DATA REGISTER, IF THERE IS DATA
 TO BE READ, AND RETURNS A BYTE OF DATA READ FROM RECEIVE DATA REGISTER
 */

uint8_t receiveUART(void){
	uint8_t rxData = 0;

	//IF THERE IS DATA IN RECEIVE DATA REGISTER
	// USART_ISR_RXNE EXPANDS TO (1 << 5)
	if (USART1_ISR & USART_ISR_RXNE){
		rxData = USART1_DR;
	}

	return rxData;
}

/*
 transmitUART(uint8_T data)
 This function sends a byte of data over UART
 */
void transmitUART(uint8_t data){
	//WAIT UNTILL TRANSMIT DATA REGISTER IS READY TO TAKE DATA
	//USART_ISR_TXE EXPANDS TO (1 << 7)
	while (!(USART1_ISR & USART_ISR_TXE));

	USART1_DR = data;
}

void transmitUART_String(const char *str) {
    while (*str) {
        transmitUART((uint8_t)*str);
        str++; // Move to the next character
    }
}

/*
 configUserButton
 CONFIGURES PC13 (B1) AS A DIGITAL INPUT
 */
void configUserButton(void){
	GPIOC_MODER &= ~(3u << (USER_BUTTON_PIN * 2)); // 00 = input mode
}

/*
 isButtonPressed
 RETURNS TRUE IF B1 IS CURRENTLY HELD (ACTIVE-LOW)
 */
bool isButtonPressed(void){
	return ((GPIOC_IDR & (1u << USER_BUTTON_PIN)) == 0);
}

/*
 initSysTick
 CONFIGURES SYSTICK TO INTERRUPT EVERY 1ms (ASSUMES 16MHz HSI, NO PLL)
 */
void initSysTick(void){
	SYSTICK_LOAD = 16000u - 1u;
	SYSTICK_VAL  = 0;
	SYSTICK_CTRL = SYSTICK_CTRL_CLKSOURCE | SYSTICK_CTRL_TICKINT | SYSTICK_CTRL_ENABLE;
}

/*
 SysTick_Handler
 CORE INTERRUPT HANDLER, FIRES EVERY 1ms
 */
void SysTick_Handler(void){
	g_millis++;
}

/*
 millis
 RETURNS MILLISECONDS ELAPSED SINCE SYSTICK WAS ENABLED
 */
uint32_t millis(void){
	return g_millis;
}

/*
 INIT UART
 THIS FUNCTION CONTAINS ALL CODE TO INITIALIZE UART
 */
void initUART(void){

	// INITIALIZE CLOCKS
	initClocks();

	//CONFIGURE PINS TO UART1
	configUart1Pins();

	// CONFIGURE UART1
	configureUART1();

	//CONFIGURE LD2
	configureLD2();

	//CONFIGURE USER BUTTON
	configUserButton();

	//START MILLISECOND TIMEBASE
	initSysTick();
}

void LD2_ON(void){
	LD2 |= (1 << 5);
}

void LD2_OFF(void){
	LD2 &= ~(1 << 5);
}

/*
 applyModeToLD2
 TRANSMITTER MODE -> LD2 SOLID ON. RECEIVER MODE -> LD2 OFF (TOGGLED BY REMOTE COMMANDS INSTEAD)
 */
void applyModeToLD2(DeviceMode_t mode){
	if (mode == MODE_TRANSMITTER){
		LD2_ON();
	} else {
		LD2_OFF();
	}
}

/*
 delayMs
 BLOCKING DELAY BUILT ON THE EXISTING SYSTICK MILLISECOND COUNTER
 */
void delayMs(uint32_t ms){
	uint32_t start = millis();
	while ((millis() - start) < ms);
}

/*
 announceTransmitterMode
 BLINKS LD2 TWICE (500ms ON / 500ms OFF EACH) THEN LEAVES IT SOLID ON
 CALLED ONLY WHEN THIS BOARD NEWLY BECOMES THE TRANSMITTER
 */
void announceTransmitterMode(void){
	for (uint8_t i = 0; i < 2; i++){
		LD2_ON();
		delayMs(500);
		LD2_OFF();
		delayMs(500);
	}
	LD2_ON();
}

int main(void){
	// SET UP UART, BUTTON, SYSTICK
	initUART();

	// Default: STM32 boots as TRANSMITTER, Nano boots as RECEIVER (complementary).
	DeviceMode_t currentMode = MODE_TRANSMITTER;
	applyModeToLD2(currentMode);

	bool buttonWasPressed  = false;
	uint32_t pressStartTime = 0;
	bool holdHandled        = false;

	while (1){

		/* ---- Handle incoming command from the Nano ---- */
		uint8_t received_char = receiveUART();
		if (received_char == CMD_TOGGLE_LED){

			// RECEIVER MODE: REMOTE ASKED US TO TOGGLE OUR INDICATOR
			LD2 ^= (1 << 5);

		} else if (received_char == CMD_TOGGLE_MODE){

			// ONLY THE TRANSMITTER INITIATES A MODE SWITCH; WE JUST FOLLOW
			currentMode = (currentMode == MODE_RECEIVER) ? MODE_TRANSMITTER : MODE_RECEIVER;
			if (currentMode == MODE_TRANSMITTER){
				announceTransmitterMode();
			} else {
				applyModeToLD2(currentMode);
			}
		}

		/* ---- Local button state machine (B1, PC13) ---- */
		bool pressed = isButtonPressed();

		if (pressed && !buttonWasPressed){
			// Just pressed: start timing
			pressStartTime = millis();
			holdHandled = false;
		}

		// ONLY THE TRANSMITTER MAY INITIATE A MODE SWITCH FROM ITS OWN BUTTON
		if (currentMode == MODE_TRANSMITTER){
			if (pressed && buttonWasPressed && !holdHandled){
				if ((millis() - pressStartTime) >= HOLD_THRESHOLD_MS){
					// Held 3s: switch to receiver, tell the Nano to become transmitter
					currentMode = MODE_RECEIVER;
					applyModeToLD2(currentMode);
					transmitUART(CMD_TOGGLE_MODE);
					holdHandled = true;
				}
			}
		}

		if (!pressed && buttonWasPressed){
			uint32_t heldFor = millis() - pressStartTime;
			if (!holdHandled && heldFor >= DEBOUNCE_MS){
				// Short click (released before the 3s threshold)
				if (currentMode == MODE_TRANSMITTER){
					transmitUART(CMD_TOGGLE_LED);
				}
			}
		}

		buttonWasPressed = pressed;
	}
}
