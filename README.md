# RoomLevel

Build a handheld level and room meter with an Arduino Nano, two sensors, and a SH1106 OLED. Set a reference for tilt, hold a distance reading, or record the dimensions of a room.

| Mode | What you see on the OLED |
| --- | --- |
| **Level** | Tilt in degrees from the reference |
| **Distance** | Live distance in meters and a held reading |
| **Room** | Floor area and perimeter of a rectangular room |
| **Walls** | Total length of four walls and gross wall area after you enter the common height |

[OLED previews](#oled-previews) · [Wiring](#wiring) · [Controls](#controls) · [Install the program](#install-the-program) · [Bench checks](#bench-checks)

## OLED previews

These renders show sample readings on a 128 × 64 SH1106 module with blue pixels. The text and row positions follow the sketch.

| Level | Distance |
| --- | --- |
| ![RoomLevel level screen showing zero degrees](images/oled-level.png) | ![RoomLevel distance screen showing live and held distances](images/oled-distance.png) |

| Room | Walls |
| --- | --- |
| ![RoomLevel room screen showing floor area and perimeter](images/oled-room.png) | ![RoomLevel wall screen showing total wall length and gross area](images/oled-walls.png) |

## Wiring

![Wiring diagram for the Nano, three I²C modules, three pushbuttons, and optional battery supply](wiring.svg)

[Open the wiring diagram at full size](wiring.svg). Use USB power for the first test.

## Parts

- Classic Arduino Nano with an ATmega328P.
- MPU6050 and VL53L1X I²C modules.
- SH1106 I²C OLED display with 128 × 64 pixels. The sketch uses address `0x3C` by default.
- Three normally open pushbuttons, wires, and a USB data cable.
- For battery operation, a protected one-cell LiPo battery, a compatible charger, a regulated 5 V boost module, and a power switch.

## Connections

Disconnect power before you connect or change wires. For the direct connections in the diagram, use modules that accept 5 V power and 5 V I²C signals. Check the power and logic ratings of each module.

| Nano pin | Connection |
| --- | --- |
| A4 | SDA of the MPU6050, VL53L1X, and SH1106 |
| A5 | SCL of the MPU6050, VL53L1X, and SH1106 |
| GND | GND of all modules and the common ground for the pushbuttons |
| 5V | Power inputs of compatible 5 V modules |

Set the MPU6050 address to `0x68` with AD0 low if that pin is available. The VL53L1X uses address `0x29`. If the SH1106 module uses address `0x3D`, set `oledAddress` to `0x3D` in the sketch. Follow the module supplier's instructions for any unused control pins.

For a module with 3.3 V power and 3.3 V I²C, use a regulated 3.3 V supply and a bidirectional I²C level shifter. Connect the Nano SDA and SCL to the high-voltage side at 5 V. Connect the module SDA and SCL to the low-voltage side at 3.3 V. Connect the Nano, level shifter, regulator, and module grounds together.

For battery operation, the diagram shows a one-cell charger and protection module with separate battery and protected output terminals. Connect the switch in series with the positive input of the boost module. Measure the boost output and set it to 5.0 V before you connect it to the Nano. Switch off the battery supply when you charge the LiPo or connect the Nano to USB.

## Controls

Put these labels next to the controls on the case.

| Label | Type | Connection | Function |
| --- | --- | --- | --- |
| MODE | Normally open pushbutton | Nano D2 to GND | Select the next mode |
| SET | Normally open pushbutton | Nano D3 to GND | Set the level reference or save a measurement |
| CLR | Normally open pushbutton | Nano D4 to GND | Reset the reference or clear the measurements in the current mode |
| POWER | ON/OFF switch | In series between the protected battery positive output and the boost module positive input | Switch the battery supply on or off |

Use the Nano's internal pull-up resistors for MODE, SET, and CLR. Connect each pushbutton between its input pin and GND. If a pushbutton has four terminals, use a continuity meter to find two terminals that connect only when you press the button.

The Nano's built-in RESET button restarts the program and clears the saved measurements. The POWER switch controls the battery supply. To switch off a USB-powered device, disconnect the USB cable.

## Install the program

1. Open [RoomLevel.ino](RoomLevel/RoomLevel.ino) in Arduino IDE. Keep the sketch in the `RoomLevel` folder.
2. Install Arduino AVR Boards in Boards Manager. Select **Arduino Nano**.
3. Install **VL53L1X** by Pololu and **SSD1306Ascii** by Bill Greiman from Library Manager. The SSD1306Ascii library supports the SH1106 display.
4. Select the Nano port. Verify and upload the sketch. If the upload fails with an older Nano, try **ATmega328P (Old Bootloader)**.
5. If the display stays blank, open Serial Monitor at 115200 baud and reset the Nano. Check the display address, power, and wiring.

## Install and calibrate the sensors

Attach the MPU6050 firmly to the case, with its positive Z axis perpendicular to the base and pointing up. Put the device on a known level surface. Wait for the value to become stable and press SET to set the reference. With the base upright, the device indicates a match when the angle from the reference is 0.5° or less. This is the display threshold. Measure the accuracy during testing. Set a new reference when necessary after power-up.

Mount the VL53L1X at the front of the case. Keep the sensor opening clear. Use a flat rear face as the start point for room and wall measurements.

1. Put the rear face at a known distance from a flat target. Use a tape measure to get this distance.
2. Point the sensor straight at the target. Read the value in Distance mode.
3. Subtract the displayed distance from the tape distance. Enter the difference in millimeters in `rearOffsetMm`.
4. Upload the sketch again. Check the corrected result at other distances.

The sketch adds this offset in Room and Walls modes. Distance mode shows the reading from the sensor. The sensor can measure up to 4 m under specified conditions. Bright light and a dark target can reduce the usable range. Use a straight path to the target and wait for a valid reading before you press SET. Confirm long measurements with a tape measure.

## Operation

The device starts in Level mode. Press MODE to go through Distance, Room, and Walls, then return to Level. Press and release a pushbutton once for each action. Saved measurements stay available when you change modes. Power-off clears them.

| Function | Measurement | SET | CLR |
| --- | --- | --- | --- |
| Level | Angle from the reference | Set the current angle to zero | Restore the sensor reference |
| Distance | Distance in meters | Save the latest valid reading on the Held line | Clear the held value |
| Room | Floor area and perimeter of a rectangle | Save the length, then the width | Clear both dimensions |
| Walls | Sum of four wall lengths and optional gross wall area | Save each wall length in sequence, then save the common height if necessary | Clear the wall measurements |

In Level mode, hold the device still before you press SET. In Distance, Room, or Walls mode, wait for a valid distance before you press SET. In Room and Walls modes, press CLR to start a new set after you complete the current set.

To measure a room dimension, put the rear face against the wall at one end. Point the sensor at the opposite wall. Keep the beam parallel to the dimension. To measure the height, put the rear face on the floor and point the sensor straight up.

The room area is length × width. The room perimeter is 2 × (length + width). The gross wall area is the sum of four wall lengths × the common height. For paint estimates, subtract the areas of doors and windows separately. The room area formula applies to rectangular floors.

## Bench checks

| Check | Procedure | Expected result |
| --- | --- | --- |
| Level reference | Zero the device on a level surface. Put it on a known slope, then return it to the same surface. | The tilt changes on the slope and returns to approximately 0°. |
| Distance | Measure a flat target at 0.50 m, 1.00 m, and 2.00 m. Compare each result with the tape distance. | Each reading updates. Record three readings and the error at each distance. |
| Invalid distance | Point the sensor into open space, wait for `No valid range`, and press SET in Room mode. | The sketch keeps the current measurement step. |
| Room | Use perpendicular dimensions of 3.00 m and 2.00 m, if both give valid readings. | The calculated targets are 6.00 m² and 10.00 m. |
| Walls | Use four lengths of 3.00 m, 2.00 m, 3.00 m, and 2.00 m. Use a height of 2.50 m. | The calculated targets are 10.00 m and 25.00 m². |
| Buttons | Hold SET for one second during a valid reading. Press CLR. | One press saves one reading. CLR returns to the first step in the current mode. |

## References

- [Arduino Nano hardware and pinout](https://docs.arduino.cc/hardware/nano)
- [ST VL53L1X data sheet](https://www.st.com/resource/en/datasheet/vl53l1x.pdf)
- [Pololu VL53L1X Arduino library](https://github.com/pololu/vl53l1x-arduino)
- [InvenSense MPU6050 register map](https://www.olimex.com/Products/Modules/Sensors/MOD-MPU6050/resources/RM-MPU-60xxA_rev_4.pdf)
- [SSD1306Ascii Arduino library](https://github.com/greiman/SSD1306Ascii)

## License

This project uses the [MIT License](LICENSE).
