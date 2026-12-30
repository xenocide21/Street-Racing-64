STREET RACER 64  -  version @VERSION@, in development
An open-world street racer for the Nintendo 64, by Xenocide21

------------------------------------------------------------------------
PLAYING
------------------------------------------------------------------------
This download has the game's N64 ROM and NetCart Desktop, an N64 emulator
with NetCart online play, set up to start the game.

  Windows:  double-click "Play Street Racer 64.bat"
  Linux:    run ./play.sh   (x86-64)
  Mac:      UNTESTED, see MAC below   (Intel, macOS 12 or newer)

Manual.pdf explains everything: races, shops, tuning, the campaign.

MAC (UNTESTED): this download has not been tried on a real Mac yet. Please
tell us in a comment on the itch.io page how it runs on yours.
Requirements:
  - macOS 12 Monterey or newer
  - an Intel processor. A Mac with an Apple processor may run it through
    Rosetta; that is untested too
  - for full speed, graphics with Metal (System Report > Graphics/Displays
    shows it). Without Metal it plays on the slower core, which is too slow
    on old Macs: an older version ran at about 10 fps on an old Mac mini
  - about 400 MB of free disk space
The first time:
  1. Right-click "NetCart Desktop" and choose Open, then Open again. The app
     has no Apple signature, so macOS blocks a normal double-click.
     From macOS 15: double-click it once, then go to System Settings,
     Privacy & Security, and click Open Anyway.
  2. Click "Choose ROM..." and pick street_racing_64.z64 from this folder.
     The app remembers it: next time, open it and press Start.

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

Picture (in the launcher) draws the game in HD, 2x or 4x, or supersampled for
smooth edges. It needs the ares core and a good graphics card.

Esc opens the emulator's pause menu. F11 is fullscreen. The game saves by
itself; START > SAVE GAME saves at once.

The ROM (street_racing_64.z64) also runs in the ares emulator. It needs the
Expansion Pak (8 MB) and saves to SRAM, 256 kbit. Online play needs
NetCart Desktop (or a NetCart adapter, once the hardware exists).

Updating? Your save carries on, as long as the ROM keeps its name. For online
play everyone needs the same version.

------------------------------------------------------------------------
ON A REAL N64
------------------------------------------------------------------------
It runs on a real Nintendo 64. A player confirmed version 0.23.1 on a
European (PAL) console with a SummerCart64. This version has only run in
emulators so far. You need:
  - a flash cart, with the save type set to SRAM 256 kbit
  - the Expansion Pak

Before version 0.23.1 the opening film froze real consoles. Players
reported it, found a way around it and ran the tests that led to the
repair. Thank you!

We have no reports yet from NTSC consoles (America, Japan) or from other
flash carts. If you try one, tell us in a comment on the itch.io page how
it went. Should the game ever stop, it shows a short line to send us.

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

ANALOG PEDALS AND RUMBLE, with a gamepad: in NetCart Desktop, before you
press Start, set "OPX in the expansion port" to "With your gamepads". The
game then changes to a layout of its own, and names the buttons as they are
printed on your controller. On an Xbox gamepad:
  Right / left trigger   Gas / brake, by how far you pull it
  Left stick             Steer
  LB                     Handbrake; in drag races: shift up
  RB                     Nitrous
  A                      Enter a race or shop, challenge a rival
  X or Back              City map
  Y / B                  Camera / look back
  Left stick, pressed    Horn
OPX is the Orion Peripheral Expansion, an open design for an adapter in the
port under the N64. NetCart Desktop has a virtual one; there is no hardware
yet. Without it the table above applies.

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
  OPX (Orion Peripheral Expansion):
    https://github.com/xenocide21/Orion-Peripheral-Expansion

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
