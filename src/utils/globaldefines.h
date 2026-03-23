#ifndef GLOBALDEFINES_H
#define GLOBALDEFINES_H

#define DEV_2XX  "212"  // Macro for device 2XX
#define DEV_1XX  "102"  // Macro for device 1XX
#define DEV_SI3K  "33"  // Macro for device C-3K

// Memory offset to the timezone info in the SI-3K EEPROM
#define EEPROM_TIMEZONE_SHIFT 153
#define EEPROM_LENGTH 30
#define EEPROM_RANGES_SHIFT 0x24
#define EEPROM_SN_SHIFT 4
#define EEPROM_FW_SHIFT 107
#define EEPROM_INTERVAL_SHIFT 0x3E
#define EEPROM_DELAY_SHIFT 0x31



#endif // GLOBALDEFINES_H
