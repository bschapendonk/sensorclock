# Setup page

Open `setup/index.html` from the disk in Chrome or Edge. The page does not use the internet. Firefox and
Safari possibly do not support USB serial. Keep the files of the directory together.

- `src/setup/setup.h` describes the messages between the page and the clock. USB and Bluetooth use the same
  messages. The clock never sends the WiFi password.
- After it connects, the page sends the character CAN. The clock then removes an incomplete message of a previous
  connection. Without this, the clock can save a part of a WiFi password.
- The page does not permit changes while the clock saves the settings.
- The page can show a brightness or a light effect on the clock without a change of the settings (`preview.c`). A
  preview of the brightness stops after 5 seconds. A light effect stops if the page does not send messages for
  5 seconds.
- The scripts are not modules, because a browser does not permit modules from the disk.
- The time zone list comes from the IANA database.

## Design rules

These rules come from the guidelines of the Nielsen Norman Group and from WCAG 2.2:

- Use words that the user knows. Show technical data only in "Technical details".
- Keep items together that the user changes together, for example all settings for the night.
- Each control has one function. A checkbox enables an effect. The button only shows a preview.
- Show at all times what the clock shows and which changes are not saved.
- Let the clock find the WiFi networks. Do not make the user remember a name.
- Blue is for actions. Red is only for errors and for the time.
- Do not use only a color to show a result. Also show a text.
- The first part of a brightness slider has small steps, because the eye sees small changes better when the light
  is weak.
- Text has a contrast of 4.5:1 or more. The borders of controls have a contrast of 3:1 or more.

## BOOTSEL button

- Push for less than 2 seconds: set Bluetooth to on or off.
- Hold for 10 seconds: do a factory reset. After 2 seconds, the display shows the remaining seconds. Release the
  button to stop the factory reset.

## Bluetooth

- Bluetooth is off until the user pushes the button. It stops after 5 minutes without a connection.
- The first time, the clock shows a PIN of 6 digits. The user types the PIN on the computer. The first connection
  can take more than 30 seconds.
- The clock remembers 4 computers. The factory reset erases them. After that, the user must also remove the clock
  from the Bluetooth devices of the computer.
- The computer starts the pairing, not the clock. If the clock starts it, Windows does the pairing itself and
  Chrome does not ask for the PIN. The page first reads a protected value. The error from the clock makes Chrome
  ask for the PIN.

## Security

- The Bluetooth connection is encrypted (LE Secure Connections). `bluetooth_service.gatt` permits a message only
  after the PIN is correct.
- BTstack accepts all pairing methods by default. One method uses a secret that the clock does not have. BTstack
  then uses zeros, and a computer can connect without the PIN. Thus the firmware accepts only the PIN
  (`sm_set_accepted_stk_generation_methods`). Do not remove this line.
- Only the button and a computer with a correct PIN can make the time of Bluetooth longer.
- A different device can use the same name as the clock. Thus the page tells the user to stop if the computer does
  not ask for a PIN the first time.
- The browser refuses scripts and styles in the HTML, and all access to the network (Content Security Policy).
- The clock has no web server and no update through WiFi. It only sends requests to the network.
- DNS and NTP have no encryption. A person with access to the network can change the time of the clock.
- `tests/` contains tests of the code that reads the settings, the DNS messages and the NTP messages. They use
  messages with random errors.
