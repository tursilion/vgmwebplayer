This doc is out of date. All vizzes run in lower 8k and let the music fill the upper 24k, except the last 128 bytes which is reserved for the credits text.

---

-note that all vizzes need to be updated for the new player (and in some cases just to work again)

-Each visualizer is its own player application, running in 24k high mem (and using 8k low).
-Menu is also a separate app, running in cart space (can be asm for that reason, or can use different RAM/stack).

-Each vis starts up and can check the following addresses for configuration information:

>2008 - PlayerID - if it matches, can skip graphics init
>200A - Bank ID of song (each song needs to start at a unique cartridge bank)
>200C - name of song (28 chars, space padded and centered)
>2028 - credits line 1 (28 chars, space padded and centered)
>2044 - credits line 2 (28 chars, space padded and centered)

(free till >2080, I think).

On song end, jump back to cartridge bank 0 at >6100 (re-entry point for menu). Menu select the next song and either load the new visualizer or jump back to restart the existing one, after setting up the data above.

Make sure players don't let the damn screen blank. ;) They should disable interrupts except the ones they need. QUIT must be MANUALLY detected - see below. So if interrupts are enabled, disable QUIT. (Or the menu can just set the timeout value to an odd number - it needs to do it each time in case the visualizer overwrites it, but this is easiest).

They also need to support pressing spacebar and F9 to exit. (They should ignore the keys until they are detected released, since they may start back up quickly). If they don't use KSCAN they must put the scancode at >8375. (Might use kscanfast and just remap '9' to F9's code for speed's sake).

Since the musical banks that will most often be selected can not contain a cartridge header, QUIT must be manually detected, and before exit, the cartridge should reset the cartridge bank to >6000. This ensures it will be selectable from the menu again. (So, detect quit in viz back to menu, then menu detects QUIT and reboots.)

The menu program will re-check the keyboard at >8375, and if F9 was pressed, return to menu, otherwise it will select the next song in the list.

Player IDs (not sure what meaning I intended..)

5AA1	-	Chuck Rock
5BA2	- 	Piano
5CA3	-	Blinkenlights
5DA4	-	Singing Heads 		(not done)
5EA5	-	Animusic Balls
5FA6	-	Voiceprint			(not done)
60A7	-	Scope (or Scopex4)	(not done)
61A8	- 	FFT					
62A9	-	DDR					(not done)
63AA	-	Rock Band			(not done)
64AB	-	Scrolling music notes (not done)

24k memory map:
A000 - EFFF - Visualizer
F000 - FFFF - menu

8k memory map:
2000 - 207F - persistent data (128 bytes)
2080 - 27FF - menu data and stack (2k-128)
2800 - 3FFF - visualizer data and stack (6k)
