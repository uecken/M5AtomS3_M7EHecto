# Project

Check hackster.io page for building RFID Reader.
https://www.hackster.io/thefullofmoon/m5-uhf-reader-047724

# M5AtomS3 RFID Scanner

An RFID scanner using M5AtomS3 and M7E-Hecto UHF RFID reader. It scans RFID tags only while the button is pressed and outputs the EPC and RSSI values of read tags via serial communication.

## Features

- RFID scanning only while M5AtomS3 button is pressed
- Serial output of EPC and RSSI values from read RFID tags
- Dedicated settings for M7E-Hecto module

## Hardware Connection

### M5AtomS3 and M7E-Hecto Connection

| M5AtomS3 | M7E-Hecto | Description |
|----------|-----------|-------------|
| G1       | TX        | Receive from RFID module |
| G2       | RX        | Transmit to RFID module |
| 3.3V     | VCC       | Power supply |
| GND      | GND       | Ground |

## Serial Settings

- **Baud Rate**: 115200 bps
- **Data Bits**: 8
- **Parity**: None
- **Stop Bits**: 1

## Output Format

Read RFID tags are output to serial in the following format:

```
EPC,RSSI
```

### Output Example

```
e28069950000600636c675ad,-62
e28069950000700636c675ac,-61
e2806f12000000021fc2ff65,-57
```

- **EPC**: RFID tag EPC (Electronic Product Code) displayed in hexadecimal
- **RSSI**: Received Signal Strength Indicator (dBm)

## Usage

1. **Hardware Connection**
   - Connect M5AtomS3 and M7E-Hecto according to the connection diagram above
   - Connect M5AtomS3 to PC via USB cable

2. **Software Upload**
   ```bash
   pio run -t upload
   ```

3. **Check Serial Monitor**
   ```bash
   pio device monitor
   ```

4. **Execute Scanning**
   - Press M5AtomS3 button to start scanning
   - Release button to stop scanning
   - RFID tags detected during scanning are output to serial

## Configuration Parameters

### RFID Module Settings

- **Region**: Japan (REGION_JAPAN)
- **Read Power**: 5.00 dBm
- **Protocol**: GEN2
- **Antenna Port**: 1

### Baud Rate Settings

- **RFID Module**: 115200 bps
- **Debug Output**: 115200 bps

## Troubleshooting

### When RFID Module Doesn't Respond

1. **Check Wiring**
   - Verify G1 and G2 connections are correct
   - Check power and ground connections

2. **Check Baud Rate**
   - Confirm M7E-Hecto default baud rate is 115200 bps

3. **Check Antenna**
   - Verify antenna is properly connected
   - If "High return loss" error appears, check antenna connection

### When Tags Cannot Be Read

1. **Adjust Read Power**
   - Current setting is 27.00 dBm
   - Adjust `rfidModule.setReadPower()` value as needed

2. **Tag Distance**
   - Place UHF RFID tags at appropriate distance (typically 10cm to several meters)

3. **Tag Orientation**
   - Adjust tag orientation for optimal reading


## Precautions

  - Take care the frequency and power meets local certification.

## Official Documentation
--------------

* **[Hookup Guide](https://learn.sparkfun.com/tutorials/simultaneous-rfid-tag-reader-hookup-guide)** - Hookup guide for the RFID shield.
* **[Installing an Arduino Library Guide](https://learn.sparkfun.com/tutorials/installing-an-arduino-library)** - Basic information on how to install an Arduino library.
* **[Product Repository](https://github.com/sparkfun/Simultaneous_RFID_Tag_Reader)** - Main repository (including hardware files) for the RFID Shield.

## License
-------------------

This product is _**open source**_! 

The **code** is beerware; if you see me (or any other SparkFun employee) at the local, and you've found our code helpful, please buy us a round!

Please use, reuse, and modify these files as you see fit. Please maintain attribution to SparkFun Electronics and release anything derivative under the same license.

Distributed as-is; no warranty is given.

- Your friends at SparkFun.