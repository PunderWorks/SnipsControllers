# Building a pair of Snips V2 controllers

This guide covers the parts to buy and the assembly steps once you have the assembled V2 boards
(`PCB/v2.x/snips`). Controllers come in pairs, one for each hand, so the parts list gives quantities per controller
and for a pair. It assumes the standard shell, which takes a swappable 14500 cell. The pouch-cell variant is at the end.

## Tools needed

* M2 Torx screwdriver
* Spudger
* Painter's Tape
* CA Glue
* Needlenose pliers
* Soldering iron + Solder
* Solder wick or a desoldering pump
* Tweezers
* Crimpers for DuPont and JST PH connectors

<img src="photos/assembly/assembly_00_tools_and_parts.jpg" width="260">

## Parts to buy

| Item | Part | Per controller | Order for a pair | Notes |
|---|---|---|---|---|
| Thumbstick | [GuliKit PS5 TMR sticks](https://www.amazon.com/dp/B0D96F529K) | 1 | 1 pack (2 sticks) | Soldered to `J_STICK1` |
| Trigger spring | [PS5 L2/R2 trigger torsion spring](https://www.amazon.com/dp/B08XY2N9D1) | 1 | 1 pack | Steel torsion spring, 0.35 mm wire |
| Battery contact | [Keystone 5222](https://www.digikey.com/en/products/detail/keystone-electronics/5222/2745881) | 1 | 2 | 14500 bay |
| Battery contact | [Keystone 5223](https://www.digikey.com/en/products/detail/keystone-electronics/5223/316374) | 1 | 2 | 14500 bay |
| Battery connector | 2-pin JST PH female housing (PHR-2) and 2 crimp terminals (SPH-002T-P0.5S) | 1 | 2 | Crimped onto the contact wires, which plug into the board's `BT1` |
| Battery wire | Thin stranded wire, red and black, about 28 AWG | about 10 cm of each | about 20 cm of each | From the contacts to the connector |
| Screws | [M2 x 10 mm coarse-thread self-tapping, Torx button head](https://www.mcmaster.com/products/92727a585/) | 4 | 8 | Fine-pitch M2 self-tappers hold poorly. Any head under 4.4 mm fits |
| Antenna | [SparkFun PCB Antenna, U.FL, 2.4 GHz (WRL-18086)](https://www.sparkfun.com/pcb-antenna-u-fl-2-4ghz.html) | 1 | 2 | 50 x 10 mm. Goes on the XBee, or on the ESP32 if there is no XBee |
| Trigger magnet | [2 x 2 mm N52 cylinder magnet](https://www.amazon.com/dp/B086R4SM81) | 1 | 2 | Either polarity works; calibration handles both |
| OLED | [0.96" 128x64 I2C OLED, 4-pin](https://www.aliexpress.us/item/3256805954920554.html) | 1 | 2 | 24.85 x 27 mm board, snaps into the top shell. [Waveshare 0.96" OLED (C)](https://www.waveshare.com/0.96inch-oled-module-c.htm?sku=24102) should also work but is 26 x 26 mm and may not snap in |
| OLED header | 4-pin right-angle male pin header, 2.54 mm pitch | 1 | 2 | Replaces the straight header the OLED ships with. Usually sold as a breakable 1 x 40 strip |
| OLED cable | Qwiic (JST SH 4-pin) cable, with Dupont female crimp terminals and housing for the OLED end | 1 | 2 | Board `U_OLED1` to the OLED's pin header. Cut short and crimped to length (step 1.4) |
| XBee carrier | XBee carrier board, `PCB/v2.x/xbee-carrier` | 1 | 2 | Comes assembled, with the XBee 3 PRO Micro already on it. Needed to talk to Amidala droids |
| Cell | [Keeppower 1300 mAh 14500, protected, button top](https://illumn.com/14500-keeppower-p1413tc-1300mah-3-6v-protected-button-top-usb-c-charge-port.html) | 2 | 4 | One in use and one spare. The v2 carrying case holds four spares. Use 3.7 V Li-ion, not 3.2 V LiFePO4 |
| Wrist strap | Strap with a thin flat loop, about 3 x 1 mm | 1 | 2 | Threads through the two slots in the bottom shell |
| Light pipe | Clear (transparent) 1.75 mm 3D-printer filament | about 5 cm | about 10 cm | Carries the status LED's light to the rear of the shell (step 5.4) |

## Printed parts

Print one set per controller from `export/print/stl`. Orientation and support notes are in
[`export/print/README.md`](export/print/README.md).

- `TopShell`, `StickCap`, `BottomShell`, `BatteryPanel`
- `Trigger`, `TriggerPost`, `Bumper`, `PowerButton`
- `FaceButton1` to `FaceButton6`, `SideButtonL1`, `SideButtonL2`, `SideButtonR1`, `SideButtonR2`

Print the `TopShell` with 4 or 5 perimeters so the screws cut into solid plastic, not infill. PETG is ideal. The model is designed for a 0.4mm nozzle. Print with 0.12 high detail layer heights. Most of the components do not need supports, but the top and bottom shell, bumper, and power button will need supports.

Pro Tip: If you can print with support filament as the support interface, you'll get a much cleaner result.

## Assembly

### 1. Prepare the board

1. **XBee carrier.** Hand-solder the carrier to `U_XBEE1` on the underside of the V2 board, with the XBee facing away
   from the board. Line up the carrier's chamfered corner with the `MH3` mounting hole. Solder through the strip of V2
   pad that extends past each castellation.
2. **Thumbstick.** Fit a GuliKit stick to `J_STICK1` on the top side and solder its pins from the underside.
3. **OLED header.** The OLED comes with a straight pin header, which is too tall to fit in the shell. Replace it with a
   right-angle header:
   1. Cut the straight header's black plastic strip away with flush cutters, so each pin can come out on its own.
   2. Heat one pin's joint, pull the pin out with tweezers, and repeat for the other three. Keep the iron on each joint
      for only a few seconds, because the glass and the flex cable are close to the pads.
   3. Clear the solder out of the four holes with solder wick or a desoldering pump.
   4. Break a 4-pin piece off the right-angle header strip. Push its short legs through the holes from the back of the
      OLED (the side without the glass). Turn it so the long legs lie flat against the back of the OLED and run along its
      length, away from the header edge, not out past it.
   5. Solder one pin, check that the header sits flat and square, then solder the other three.

   <img src="photos/assembly/assembly_1-3_oled_header_front.jpg" width="260"> <img src="photos/assembly/assembly_1-3_oled_header_side.jpg" width="260">

   **If you can't get the solder out of the holes:** break the right-angle header into single pins instead. Melt the
   solder in each hole with the iron and push one pin in at a time. Keep the pins lined up and flat against the OLED,
   so the cable plugs in and the header doesn't get in the way when the OLED goes into the shell.
4. **OLED cable.** Cut a Qwiic cable short and crimp Dupont female terminals onto the cut end. Keep it as short as you
   can while still reaching from `U_OLED1` to the OLED: extra slack is hard to fit in the top shell. Match the wires to
   the pin labels printed on the OLED (GND, VCC, SCL, SDA). The order varies between sellers, so go by the labels, not
   the pin positions.

   <img src="photos/assembly/assembly_1-4_oled_cable.jpg" width="260">

5. **Antenna.** Press the antenna's U.FL plug gently onto the XBee's U.FL connector. On a board without an XBee, plug it
   into the ESP32's U.FL connector on the top side instead — **ESP-NOW** and **Bluetooth LE** work out of the box without
   an XBee carrier, while the XBee carrier is needed for Zigbee networks.
6. **Flash and test.** Switch the board on, plug it in over USB-C and install the latest firmware with the
   [Snips Firmware Installer](https://punderworks.github.io/SnipsControllers/) in Chrome or Edge (or build and flash it
   with `pio run -t upload`). If it won't connect, force download mode: hold `SW_BOOT1` while pressing the power button. Connect the OLED with its cable and check that the screen shows. Before closing the shell,
   run Button Test and Stick Test from the menu.

### 2. Battery contacts (bottom shell)

1. Test-fit the positive (button) contact and find where its tab sticks up. Bend the tab 90 degrees so that it lines up
   with the cut-out in the bottom shell.

   <img src="photos/assembly/assembly_2-1_positive_contact_test_fit.jpg" width="260"> <img src="photos/assembly/assembly_2-1_positive_contact_tab.jpg" width="260"> <img src="photos/assembly/assembly_2-1_positive_contact_bent_tab.jpg" width="260"> <img src="photos/assembly/assembly_2-1_positive_contact_seated.jpg" width="260">

2. Take the positive contact out and solder the red (positive) battery wire to the hole in its tab. Keep the joint as
   flat as you can.

   <img src="photos/assembly/assembly_2-2_solder_positive_wire.jpg" width="260">

3. Push the black (negative) wire through the hole in the bottom shell for the negative contact. With the wire through the hole,
   solder it to the hole in the negative contact.

   <img src="photos/assembly/assembly_2-3_negative_wire_through_shell.jpg" width="260"> <img src="photos/assembly/assembly_2-3_solder_negative_contact.jpg" width="260">

4. Drop the contacts into their U-shaped pockets in the `BottomShell`: the positive contact at the rear (palm) end, the
   negative contact at the front (trigger) end. The ledges beside the bay are marked **+** and **-**. The crush ribs hold
   each contact in place while you work.

   <img src="photos/assembly/assembly_2-4_positive_contact_in_pocket.jpg" width="260"> <img src="photos/assembly/assembly_2-4_negative_contact_in_pocket.jpg" width="260">

5. Put a dab of hot glue or CA glue on the top edge of each contact plate, in the relief step where the wire leaves the
   tab. CA glue can leave a white film (bloom) on the cell, so give it a day to cure before putting a cell in.

   <img src="photos/assembly/assembly_2-5_glue_contact.jpg" width="260">

6. Run the wires to where the JST connector will sit and cut them so there is very little slack. They will not be the
   same length. Crimp a 2-pin JST PH female connector onto the ends, with the positive wire in pin 1 and the negative
   wire in pin 2. Put a cell in and check with a multimeter that pin 1 reads positive.

### 3. Trigger (bottom shell)

1. Glue the magnet into the pocket in the trigger's magnet tab with CA glue. Either side can face up. **You must run
   Trigger Calibration (step 7) before using the trigger**: it learns which way the reading moves for your magnet. If you
   flip or replace the magnet later, run Trigger Calibration again.

   <img src="photos/assembly/assembly_3-1_trigger_magnet.jpg" width="260">

2. Slide the `TriggerPost` through the trigger's D bore.

   <img src="photos/assembly/assembly_3-2_trigger_post.jpg" width="260">

3. Put the torsion spring on the post. Fit one leg into the ear slot on the trigger. If the 0.35 mm wire won't slide
   into the slot, ream the slot.

   <img src="photos/assembly/assembly_3-3_trigger_spring.jpg" width="260">

4. Drop the post into the U-slots in the bottom shell with its neck lined up with the two lips, then push it 1 mm toward
   the closed pocket so it locks under the lips.

   <img src="photos/assembly/assembly_3-4_trigger_in_shell.jpg" width="260">

5. Secure the spring's other leg underneath the overhang on the bottom shell.

   <img src="photos/assembly/assembly_3-5_spring_leg_under_overhang.jpg" width="260">

6. Check that the trigger springs back to rest against its stop and moves through the full pull without rubbing.

### 4. Wrist strap (bottom shell)

If you want a wrist strap, put it on now, while the bottom shell is open.

1. Push the strap's loop in through one of the two slots in the rear-left corner of the bottom shell (left when looking
   from the USB end).
2. Use tweezers or pliers to pull the loop back out through the other slot.
3. Feed the strap through the loop.
4. Pull the strap to tighten it.

<img src="photos/assembly/assembly_4_wrist_strap.jpg" width="260"> <img src="photos/assembly/assembly_4_wrist_strap_threaded.jpg" width="260">

### 5. Top shell

1. **Stick cap.** Glue the `StickCap` to the seat ring on the `TopShell`. Its pegs fit only one way.

   <img src="photos/assembly/assembly_5-1_stick_cap.jpg" width="260"> <img src="photos/assembly/assembly_5-1_stick_cap_glued.jpg" width="260">

2. **OLED.** Plug the cable into the OLED. Slide the OLED in from the front under the three walls, then lift it onto the
   locating pegs. Press gently until it snaps into place on both sides.

   <img src="photos/assembly/assembly_5-2_oled_in_shell.jpg" width="260"> <img src="photos/assembly/assembly_5-2_oled_snapped_in.jpg" width="260">

3. **Buttons.** Put `FaceButton1` to `FaceButton6` into their bores, the side buttons into their openings, and the
   `PowerButton` into its guide. The power button goes in past the `MH3` screw post. Hold the side and power buttons in
   from the outside with painter's tape until the shell is closed, so they don't fall out.

   <img src="photos/assembly/assembly_5-3_buttons.jpg" width="260"> <img src="photos/assembly/assembly_5-3_buttons_taped.jpg" width="260">

4. **Light pipe.** The status LED shines out of the rear of the shell, beside the USB opening, through a short piece of
   clear filament. Push clear 1.75 mm filament into the small hole beside the USB opening from the outside and feed it
   along the curved channel until it comes out above the status LED's seat inside the shell. Trim the inside end flush
   with the seat so the filament doesn't press on the LED when the board goes in, and cut the outside end flush with
   the shell.

   <img src="photos/assembly/assembly_5-4_light_pipe_inside.jpg" width="260"> <img src="photos/assembly/assembly_5-4_light_pipe_trimmed.jpg" width="260">

### 6. Close the shell

1. Plug the OLED cable into `U_OLED1` on the board. Check that it seats fully.

   <img src="photos/assembly/assembly_6-1_oled_cable_to_board.jpg" width="260">

2. Seat the board in the top shell. It is a tight fit. Line the USB port up with its opening at the rear of the shell
   and lower the board slowly. Wiggle the thumbstick to get it through, and use a tool if needed to ease the board past
   the side buttons. Once seated, the board fits snugly. Press each face button and the power button to check that the
   OLED wires don't get in their way.

   <img src="photos/assembly/assembly_6-2_board_seated.jpg" width="260">

3. Put the `Bumper` in its slot at the front.
4. Peel the backing off the antenna and stick it to the inside of the right-hand wall of the bottom shell (right as you
   look down into it, with the trigger forward and the USB end at the rear).
5. Plug the battery connector into `BT1` on the board.

   <img src="photos/assembly/assembly_6-5_battery_connector.jpg" width="260">

6. Gently route the battery wires under the wire guides. The guides are fragile, so don't force the wires. The antenna
   cable is stiff, so make sure it doesn't push into the trigger's space.

   <img src="photos/assembly/assembly_6-6_battery_wires_routed.jpg" width="260">

7. Fit the `BottomShell` over the board.
8. From the bottom, drive the four M2 x 10 self-tapping screws through the head wells and board holes into the top-shell posts. Stop
   when the head seats. The screws form their own threads, so over-tightening strips them.

### 7. Battery and first power-up

1. Charge the cells before first use. Put a cell in with + toward the rear (palm) end. Hook the `BatteryPanel`'s tabs under the pads at the front of the
   bay, then close the panel.
2. Press the power button to turn the controller on, then double-press the power button to open the menu.
3. Follow the **[Getting Started guide](../../docs/getting-started.md)** to run **Stick Calibration**, **Trigger Calibration**, and the **Tests** menu, then pair the controller with your droid (Amidala or any custom receiver).

## Pouch-cell variant

The pouch build uses `BottomShell_Pouch` and `Trigger_Pouch` instead of `BottomShell` and `Trigger`, and has no
`BatteryPanel`. Skip step 2. Leave out the Keystone contacts, the battery connector and wire, and the 14500 cells, and buy one
YDL103035 pouch cell (10 x 30 x 37 mm) with a JST PH 2-pin lead per controller. Before plugging it in, check that the
lead's red wire goes to `BT1` pin 1. The cell sits between printed stops in the bottom shell. Use a driver that reaches
11.8 mm deep for the screws.
