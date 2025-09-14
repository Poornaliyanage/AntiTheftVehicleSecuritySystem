#include <avr/io.h>
#include <util/delay.h>
#include <avr/eeprom.h>
#include <string.h>

#define LCD_ADDR 0x27			//A1, A2 & A0 are seperated in i2c module. Then 0x27

#define IGNITION_PIN PD3		//Ignition authentication for vehicle

// RFID tag detection and troubleshoot
#define MI_OK                 0
#define MI_NOTAGERR           1
#define MI_ERR                2

// MFRC522 commands
#define PCD_IDLE              0x00
#define PCD_AUTHENT           0x0E
#define PCD_RECEIVE           0x08
#define PCD_TRANSMIT          0x04
#define PCD_TRANSCEIVE        0x0C
#define PCD_RESETPHASE        0x0F
#define PCD_CALCCRC           0x03

// MFRC522 registers
#define CommandReg            0x01
#define CommIEnReg            0x02
#define CommIrqReg            0x04
#define ErrorReg              0x06
#define Status1Reg            0x07
#define Status2Reg            0x08
#define FIFODataReg           0x09
#define FIFOLevelReg          0x0A
#define ControlReg            0x0C
#define BitFramingReg         0x0D
#define ModeReg               0x11
#define TxModeReg             0x12
#define RxModeReg             0x13
#define TxControlReg          0x14
#define TxASKReg              0x15
#define TModeReg              0x2A
#define TPrescalerReg         0x2B
#define TReloadRegH           0x2C
#define TReloadRegL           0x2D

// Mifare_One card command set
#define PICC_REQIDL           0x26
#define PICC_REQALL           0x52
#define PICC_ANTICOLL         0x93	//for if condition

#define MAX_LEN 16			//To save the string UID

const uint8_t validUID1[4] = {0x93, 0xF0, 0xE1, 0x24};  // Card 1 UID (White card)
const uint8_t validUID2[4] = {0x23, 0xB5, 0xFA, 0x12};  // Card 2 UID (Blue tag)

void initSPI(void);
void SPI_send(char data);
char SPI_receive(void);
void initiate_ignition(void);
void ignition_on(void);
uint8_t checkUID(uint8_t *serial);
void LCD_Init(void);
void LCD_SendCommand(uint8_t cmd);
void LCD_SendData(uint8_t data);
void LCD_Print(char *str);
void MFRC522_init(void);
void MFRC522_reset(void);
void MFRC522_write(uint8_t addr, uint8_t val);
uint8_t MFRC522_read(uint8_t addr);
void MFRC522_setBitMask(uint8_t reg, uint8_t mask);
void MFRC522_clearBitMask(uint8_t reg, uint8_t mask);
void MFRC522_antennaOn(void);
uint8_t MFRC522_request(uint8_t reqMode, uint8_t *TagType);
uint8_t MFRC522_toCard(uint8_t command, uint8_t *sendData, uint8_t sendLen, uint8_t *backData, uint8_t *backLen);
uint8_t MFRC522_anticoll(uint8_t *serNum);
void i2c_init(void);
void i2c_start(uint8_t address);
void i2c_stop(void);
void i2c_write(uint8_t data);

int main(void) {
    uint8_t status;
    uint8_t str[MAX_LEN];

    initSPI();
    initiate_ignition();
    MFRC522_init();
    i2c_init();  // Initialize I2C communication for LCD
    LCD_Init();

    DDRD |= (1 << IGNITION_PIN); // Set IGNITION_PIN as output

    LCD_Print("Scan vehicle ID");

    while (1) {
        status = MFRC522_request(PICC_REQIDL, str);
        if (status == MI_OK) {
            status = MFRC522_anticoll(str);
            if (status == MI_OK) {
                LCD_SendCommand(0x01);  // Clear the LCD
                LCD_Print("Scanning...");
                _delay_ms(50);
				


                if (checkUID(str)) {
                    LCD_SendCommand(0x01);  // Clear the LCD
                    LCD_Print("Access Granted");
                    ignition_on();  // Ignition will turn on if the card matches predefined UIDs
                    _delay_ms(200); // Delay to show the message
                } else {
                    LCD_SendCommand(0x01);  // Clear the LCD
                    LCD_Print("Access Denied");
                    _delay_ms(200); // Delay to show the message
                }
                LCD_SendCommand(0x01);  // Clear the LCD
                LCD_Print("Scan vehicle ID");
            }
        }
    }
}

uint8_t checkUID(uint8_t *serial) {
    // Check if the scanned UID matches one of the predefined valid UIDs
    if (memcmp(serial, validUID1, 4) == 0 || memcmp(serial, validUID2, 4) == 0) {
        return 1;  // UID is valid
    }
    return 0;  // UID is invalid
}


void initSPI(void) {
    DDRB = (1<<PB3) | (1<<PB5) | (1<<PB2);		
    SPCR = (1<<SPE) | (1<<MSTR) | (1<<SPR0);	//SPI Control Register
}

void SPI_send(char data) {
    SPDR = data;
    while(!(SPSR & (1<<SPIF)));
}

char SPI_receive(void) {
    SPI_send(0x00);
    while(!(SPSR & (1<<SPIF)));
    return SPDR;
}

void MFRC522_init(void) {
    MFRC522_reset();
    MFRC522_write(TModeReg, 0x8D);
    MFRC522_write(TPrescalerReg, 0x3E);
    MFRC522_write(TReloadRegL, 30);
    MFRC522_write(TReloadRegH, 0);
    MFRC522_write(TxASKReg, 0x40);
    MFRC522_write(ModeReg, 0x3D);
    MFRC522_antennaOn();
}

void MFRC522_reset(void) {
    MFRC522_write(CommandReg, PCD_RESETPHASE);
}

void MFRC522_write(uint8_t addr, uint8_t val) {
    PORTB &= ~(1<<PB2);
    SPI_send((addr<<1)&0x7E);
    SPI_send(val);
    PORTB |= (1<<PB2);
}

uint8_t MFRC522_read(uint8_t addr) {
    uint8_t val;
    PORTB &= ~(1<<PB2);
    SPI_send(((addr<<1)&0x7E) | 0x80);
    val = SPI_receive();
    PORTB |= (1<<PB2);
    return val;
}

void MFRC522_setBitMask(uint8_t reg, uint8_t mask) {
    uint8_t tmp = MFRC522_read(reg);
    MFRC522_write(reg, tmp | mask);
}

void MFRC522_clearBitMask(uint8_t reg, uint8_t mask) {
    uint8_t tmp = MFRC522_read(reg);
    MFRC522_write(reg, tmp & (~mask));
}

void MFRC522_antennaOn(void) {
    uint8_t temp = MFRC522_read(TxControlReg);
    if (!(temp & 0x03)) {
        MFRC522_setBitMask(TxControlReg, 0x03);
    }
}

uint8_t MFRC522_request(uint8_t reqMode, uint8_t *TagType) {
    uint8_t status;
    uint8_t backBits;

    MFRC522_write(BitFramingReg, 0x07);
    TagType[0] = reqMode;
    status = MFRC522_toCard(PCD_TRANSCEIVE, TagType, 1, TagType, &backBits);

    if ((status != MI_OK) || (backBits != 0x10)) {
        status = MI_ERR;
    }

    return status;
}

uint8_t MFRC522_toCard(uint8_t command, uint8_t *sendData, uint8_t sendLen, uint8_t *backData, uint8_t *backLen) {
    uint8_t status = MI_ERR;
    uint8_t irqEn = 0x00;
    uint8_t waitIRq = 0x00;
    uint8_t lastBits;
    uint8_t n;
    uint8_t i;

    switch (command) {
        case PCD_AUTHENT:
            irqEn = 0x12;
            waitIRq = 0x10;
            break;
        case PCD_TRANSCEIVE:
            irqEn = 0x77;
            waitIRq = 0x30;
            break;
        default:
            break;
    }

    MFRC522_write(CommIEnReg, irqEn | 0x80);
    MFRC522_clearBitMask(CommIrqReg, 0x80);
    MFRC522_setBitMask(FIFOLevelReg, 0x80);

    MFRC522_write(CommandReg, PCD_IDLE);

    for (i = 0; i < sendLen; i++) {
        MFRC522_write(FIFODataReg, sendData[i]);
    }

    MFRC522_write(CommandReg, command);
    if (command == PCD_TRANSCEIVE) {
        MFRC522_setBitMask(BitFramingReg, 0x80);
    }

    i = 2000;
    do {
        n = MFRC522_read(CommIrqReg);
        i--;
    } while ((i != 0) && !(n & 0x01) && !(n & waitIRq));

    MFRC522_clearBitMask(BitFramingReg, 0x80);

    if (i != 0) {
        if (!(MFRC522_read(ErrorReg) & 0x1B)) {
            status = MI_OK;
            if (n & irqEn & 0x01) {
                status = MI_NOTAGERR;
            }

            if (command == PCD_TRANSCEIVE) {
                n = MFRC522_read(FIFOLevelReg);
                lastBits = MFRC522_read(ControlReg) & 0x07;
                if (lastBits) {
                    *backLen = (n - 1) * 8 + lastBits;
                } else {
                    *backLen = n * 8;
                }

                if (n == 0) {
                    n = 1;
                }
                if (n > MAX_LEN) {
                    n = MAX_LEN;
                }

                for (i = 0; i < n; i++) {
                    backData[i] = MFRC522_read(FIFODataReg);
                }
            }
        } else {
            status = MI_ERR;
        }
    }

    return status;
}

uint8_t MFRC522_anticoll(uint8_t *serNum) {
    uint8_t status;
    uint8_t i;
    uint8_t serNumCheck = 0;
    uint8_t unLen;

    MFRC522_write(BitFramingReg, 0x00);
    serNum[0] = PICC_ANTICOLL;
    serNum[1] = 0x20;
    status = MFRC522_toCard(PCD_TRANSCEIVE, serNum, 2, serNum, &unLen);

    if (status == MI_OK) {
        for (i = 0; i < 4; i++) {
            serNumCheck ^= serNum[i];
        }
        if (serNumCheck != serNum[i]) {
            status = MI_ERR;
        }
    }

    return status;
}

void initiate_ignition(void) {
    DDRD |= (1<<IGNITION_PIN);
}

void ignition_on(void) {
    PORTD |= (1 << IGNITION_PIN);  // Turn on ignition
    _delay_ms(500);                // Delay for 5s
    PORTD &= ~(1 << IGNITION_PIN); // Turn off ignition
    _delay_ms(50);                // Delay for 5s
}


void i2c_init(void) {
    // Initialize I2C (TWI) interface
    TWSR = 0x00; // Prescaler value of 1
    TWBR = ((F_CPU/100000UL) - 16) / 2; // SCL frequency 100kHz
}

void i2c_start(uint8_t address) {
    // Send start condition
    TWCR = (1<<TWSTA) | (1<<TWEN) | (1<<TWINT);
    while (!(TWCR & (1<<TWINT))); // Wait for start to be transmitted

    // Load slave address into data register
    TWDR = address;
    TWCR = (1<<TWEN) | (1<<TWINT); // Clear TWINT to start transmission
    while (!(TWCR & (1<<TWINT))); // Wait for end of transmission
}

void i2c_stop(void) {
    // Send stop condition
    TWCR = (1<<TWSTO) | (1<<TWEN) | (1<<TWINT);
    while (TWCR & (1<<TWSTO)); // Wait for stop to be transmitted
}

void i2c_write(uint8_t data) {
    TWDR = data;
    TWCR = (1<<TWEN) | (1<<TWINT);
    while (!(TWCR & (1<<TWINT))); // Wait for end of transmission
}

void LCD_Init(void) {
    _delay_ms(50); // Wait for more than 40ms after VCC rises to 4.5V
    LCD_SendCommand(0x03);
    _delay_ms(5);  // Wait for more than 4.1ms
    LCD_SendCommand(0x03);
    _delay_us(150);
    LCD_SendCommand(0x03);
    LCD_SendCommand(0x02); // Set to 4-bit mode
    LCD_SendCommand(0x28); // Function set: 4-bit, 2 lines, 5x8 dots
    LCD_SendCommand(0x0C); // Display ON, cursor OFF, blink OFF
    LCD_SendCommand(0x06); // Entry mode set: increment automatically, no shift
    LCD_SendCommand(0x01); // Clear display
    _delay_ms(2);  // Delay after clearing display
}

void LCD_SendCommand(uint8_t cmd) {
    i2c_start(LCD_ADDR<<1);
    i2c_write((cmd & 0xF0) | 0x08); // Send high nibble
    i2c_write((cmd & 0xF0) | 0x0C); // Enable bit high
    i2c_write((cmd & 0xF0) | 0x08); // Enable bit low
    i2c_write((cmd << 4) | 0x08);   // Send low nibble
    i2c_write((cmd << 4) | 0x0C);   // Enable bit high
    i2c_write((cmd << 4) | 0x08);   // Enable bit low
    i2c_stop();
}

void LCD_SendData(uint8_t data) {
    i2c_start(LCD_ADDR<<1);
    i2c_write((data & 0xF0) | 0x09); // Send high nibble
    i2c_write((data & 0xF0) | 0x0D); // Enable bit high
    i2c_write((data & 0xF0) | 0x09); // Enable bit low
    i2c_write((data << 4) | 0x09);   // Send low nibble
    i2c_write((data << 4) | 0x0D);   // Enable bit high
    i2c_write((data << 4) | 0x09);   // Enable bit low
    i2c_stop();
}

void LCD_Print(char *str) {
    while (*str) {
        LCD_SendData(*str++);
    }
}



