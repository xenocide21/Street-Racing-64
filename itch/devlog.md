# 0.23.1: Street Racer 64 runs on a real Nintendo 64

**It works on console!** A player confirmed it on a European (PAL) N64 with a SummerCart64: the opening film that used to freeze now plays to its end.

**What was wrong:** the N64 draws a picture while the next one is being prepared. With sound playing as well, the console's graphics chip could be handed the next picture before it had quite finished the last one, and then it stopped for good. No emulator we tried ever showed it. The game now waits until a picture is certainly finished, in the film and in races.

**Thank you.** You reported the freeze, you found out that START gets past it, and one of you ran three test ROMs on their own console so we could find it. We could not have done this without you.

**To play on your console:** a flash cart with the save type set to SRAM 256 kbit, and the Expansion Pak. If you skipped the film with START until now, let it run this time.

**One more wish:** we have no reports from NTSC consoles (America, Japan) or other flash carts yet. If you try one, tell us how it went.

**Your save carries on.** Online, 0.23.1 plays with 0.22.1 to 0.23.0, too.
