STREET RACER 64  -  version @VERSION@, in development
An open-world street racer for the Nintendo 64, by Xenocide21

------------------------------------------------------------------------
PLAYING
------------------------------------------------------------------------
This download has the game's N64 ROM and NetCart Desktop, an N64 emulator
with NetCart online play, set up to start the game.

  Windows:  double-click "Play Street Racer 64.bat"
  Linux:    run ./play.sh   (x86-64)

Manual.pdf explains everything: races, shops, tuning, the campaign.

WINDOWS WARNINGS: NetCart Desktop is not code-signed (certificates cost
money), so Windows asks whether you trust it the first time:
  - SmartScreen ("Windows protected your PC"): click More info, then
    Run anyway.
  - Windows Firewall, when you host or join online: allow it, or online
    play cannot connect.
  - Some antivirus programs flag unsigned apps they haven't seen before.
    If yours blocks NetCart Desktop and you trust it, add an exception for
    the folder you unzipped the game into.
The app's full source is public (see below) if you want to check it.

NetCart Desktop opens with the game chosen. Press Start, and pick:
  Play offline       - the campaign and Quickplay on your own
  Host online game   - others join you over the internet (UDP port 6464);
                       then NETCART > HOST A GAME in the game's menu
  Join online game   - type the host's address; then NETCART > FIND A GAME

Esc opens the emulator's pause menu. F11 is fullscreen. The game saves by
itself; START > SAVE GAME saves at once.

The ROM (street_racing_64.z64) also runs in the ares emulator. It needs the
Expansion Pak (8 MB) and saves to SRAM, 256 kbit. Online play needs
NetCart Desktop (or a NetCart adapter, once the hardware exists).

Updating? Your save carries on, as long as the ROM keeps its name.

------------------------------------------------------------------------
ON A REAL N64: NOT CONFIRMED YET, AND YOU CAN HELP
------------------------------------------------------------------------
Players with real consoles told us that the game freezes in its opening
film. They also found the way around it: skip the film with START, and the
game plays. Thank you! We don't know the cause yet.

To play now, with a flash cart, the Expansion Pak and the save type set to
SRAM 256 kbit:
  - Hold START from the moment you switch the console on until the title
    shows. The film is skipped.
  - If the film does stop your console, the game says so and notes it on
    the save chip. Switch the console off and on: from then on it goes
    straight to the title. Your saved game is not touched.
This has been tested in emulators only.

To help us find the cause, run the hardware test, a separate download on
the itch.io page (street_racer_64_hardware_test_2.z64):
  1. Put it on your flash cart, save type SRAM 256 kbit, Expansion Pak in.
     It has its own name, so it leaves your game's save alone.
  2. Start it and let it run, about 6 minutes. It shows the scene that
     freezes in nine parts, each part without one thing.
  3. If it stops, switch the console off and on. It goes on with the next
     part. If that keeps happening, that is just what we want to know.
  4. At the end it shows a line that begins with RESULT. Type it into a
     comment on the itch.io page, with your console's region (PAL or NTSC)
     and your flash cart. No photo needed.
Hold Z while switching on to start the test over. "All OK" helps us too.

------------------------------------------------------------------------
CONTROLS
------------------------------------------------------------------------
N64 button                    Keyboard      Gamepad (Xbox layout)
Steer (stick)                 A D           Left stick
Gas (A)                       U             A
Brake, reverse (B)            O             X
Handbrake, drag shift (Z)     Space         Left trigger
Nitrous (R)                   E             Right bumper or trigger
City map (C left)             J             Right stick left
Enter, challenge (C right)    L             Right stick right
Camera (C up)                 I             Y
Look back (C down)            K             B
Stereo (D-pad up)             Up arrow      D-pad up
Frame counter (L)             Q             Left bumper
Start / pause                 Enter         Start

Rather steer with the D-pad? START > OPTIONS > CONTROLS: D-PAD. Then the
D-pad steers (arrow keys on a keyboard) and L is a second handbrake (Q, or
the left bumper). Stereo and frame counter are in the pause menu's options.

Drift: tap the handbrake while turning, then hold the gas and steer.
In menus: arrows to move, U (A) to choose, O (B) to go back.

------------------------------------------------------------------------
LINKS
------------------------------------------------------------------------
  This game's source:
    https://github.com/xenocide21/Street-Racing-64
  NetCart (spec, emulator, NetCart Desktop):
    https://github.com/xenocide21/N64-NetCart

------------------------------------------------------------------------
LINUX NOTES
------------------------------------------------------------------------
play.sh starts the app with --no-sandbox, because Ubuntu 24.04 and later
block Chromium's sandbox for programs not installed by the package
manager. The app loads only its own files and your ROMs. The fast core,
ares, needs a graphics card with a Vulkan driver and a system from about
2022 or newer (Ubuntu 22.04, Debian 12, a current SteamOS). Without them
the app plays on Mupen64Plus, which needs a faster PC.

------------------------------------------------------------------------
CREDITS
------------------------------------------------------------------------
Game and NetCart by Xenocide21, built with AI assistance (Claude).
Made with libdragon and Tiny3D. Emulator cores: ares, and mupen64plus-nx
from Orion's emulator build, with Angrylion, CXD4 and GLideN64; NetCart
Desktop runs on Electron. Fonts: Saira Stencil One and Silkscreen, under
the SIL Open Font License 1.1.
All vehicle makes, brands and people in the game are invented. Not made,
licensed or endorsed by Nintendo.
