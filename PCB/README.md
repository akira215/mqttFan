# mqttFan PCB
A dedicated PCB using ESP32C6 µC as been designed to optimize reliability and costs.

![3D view of mqttFan PCB](<screenshot/mqttFan3dView.png>)

The board connect to:

* 433MHz using a CC1101

* Thread or Wifi using ESP32C6 capability

## Tools

 The design of the PCB has been done with KiCad 10.0. Particular footprint and 3D STEP file are included in the `/library` folder for sake of maintenance

## Design

 The design is based on ESP32C6 WROOM with the following peripherials:
 * USB for power, flash device and output serial debug / info.
 * Powering circuit is done using MCP1826S 
 * A push button is also provided for very simple HMI
 * PCB is also equipped by a LED for simpl HMI
 * CC1101 for the RF transmission

 Component size has been selected to 0402, except ESD protective diodes that are smaller.

### USB

  USB socket is grounded to the main ground planes (2 sides).
  USB Lines `USB-` and `USB+` are directly connected to ESP32C6 to flash and monitor µC.
  `VBUS` is used to provide `+5V` (which is in fact lower than +5V) via a protective diode `D3`.

  All this 3 lines are protected by ESD protective diode.

### Voltage regulator

  All the board is powered using `+3.3V`. This voltage is provided by a fixed low-voltage regulator MCP1826S-3302E that can provide up to 1000mA.
  Fixed voltage regulator requires only few external component, in this case only capacitors are installed as per datasheet.

### µC ESP32C6 WROOM

ESP32C6 power up is done using decoupling capacitor (10µF // 100nF).

The `EN` pin is driven to the `+3.3V` to enable the µC. 

`GPIO9` shall be pulled up to `+3.3V` to set the µC in normal execution mode (instead of ROM serial bootloader when `GPIO9` is pulled to the ground). Despite the doc says that it has an internal pull-up, µC will not boot normally after reporg if not driven to `+3.3V`.

`GPIO8` shall be driven to `+3.3V` as doc says, in order to enter the serial bootloader reliably.

### Push Button

Push button has been connected to `GPIO9`, so it can be used to boot/flash device by driving the pin low. Indeed, no operation is required on this button to flash µC using USB directly, and push button is used by software for HMI purpose.

### Led

A led is connected to `GPIO23` for HMI purpose as well. Resistor has been calculated according to LED spec to grant the required current.

### 433MHz RF

The RF transmission is using a CC1101. The design of all the related component has been done using the datasheet requirements. In addition, routing has been done as close as possible to the reference board

* [CC1101-CC1190EM 869 MHz Reference Design](https://www.ti.com/tool/CC1101-CC1190EM869RD)

* [CC1101 Reference Design documents](https://www.ti.com/lit/zip/SWRR075)

## PCB fabrication

Gerber files are included for fabrication. A batch of PCB has been produced by JLCPCB with the following configuration:

|Base Material        |	FR-4	                             | Layers                     |	2                 |
|---------------------|------------------------------------|----------------------------|-------------------|
|Dimension            |	30 mm* 62 mm                       | PCB Qty                    |	5                 |
|Product Type         |	Industrial/Consumer electronics    | Different Design           |	1                 |
|Delivery Format      |	Single PCB	                       | PCB Thickness              |	1.6mm             |
|Specify Stackup      |	no	                               | Layer Sequence             |                   |	
|PCB Color            |	Green 	                           | Silkscreen                 |	White             |
|Material Type        |	TG135	                             | Via Covering               |	Tented            |
|Surface Finish       |	ENIG Gold Thickness: 1U"	         | Deburring/Edge rounding    |	No                |
|Outer Copper Weight  |	1 oz	                             | Gold Fingers               |	No                |
|Electrical Test      |	Flying Probe Fully Test	           | Castellated Holes          |	no                |
|Edge Plating         |	No	                               | Mark on PCB	              | Remove Mark       |
|Blind Slot           |	No	                               | Min via hole size/diameter |	0.3mm/(0.4/0.45mm)|
|4-Wire Kelvin Test   |	No	                               | Paper between PCBs         |	No                |
|Appearance Quality   |	IPC Class 2 Standard	             | Confirm Production file    |	No                |
|Silkscreen Technology|	Ink-jet/Screen Printing Silkscreen | Package Box                |	With JLCPCB logo  |
|Inspection Report    |	No	                               | Board Outline Tolerance    |	±0.2mm(Regular)   |
|UL Marking           |	No	                               | Countersink Hole           |	No                |

