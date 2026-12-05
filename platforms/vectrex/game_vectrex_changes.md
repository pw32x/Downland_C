# Changes in game_vectrex, the Vectrex's copy of game_8bit

The Vectrex port uses its own copy of the 8-bit game core, `game_vectrex`, made faster for
the Vectrex's 6809 (C only). It was checked against the repository's `game_8bit` by playing
both side by side in MAME for 8 seeds of 18,000 frames, comparing the RAM every frame: they
behaved exactly the same.

Why so much optimising: on the Vectrex, drawing takes most of each frame. The CPU has to steer
the beam through every line of the room, the objects and the text while they're drawn, so a
chamber's drawing alone takes well over half of the frame's 50,000 cycles. Whatever the game
logic uses comes out of what's left, and a frame that runs over drops the game below 30 frames
a second. So the game logic had to get as small as it could.

- **The repository's `game_8bit` is unchanged.** Every change is in the port's copy. The
  port's ball tool (`tools/ball_events.c`) runs the repository's `game_8bit` as it is.

- **No clean background (`game_data.h`, `game_data.c`).** The Vectrex has no room for the 6KB
  clean background, so the copy has no `gameData_cleanBackground`. It calls the port's collision
  map lookups directly: `cleanBackground_read`, `cleanBackground_testTerrainAt` and
  `dropFalls_lookup` (`source/collision.c`).

- **No background drawing (`draw_utils.c/.h`, `background_types.h`, `resource_types.h`).** The
  port draws everything itself, so the copy leaves out the core's drawing code. `pixelMasks`,
  which the drops' rope check uses, moved from `draw_utils.c` into `drops_manager.c`.

- **Terrain test (`physics_utils.c/.h`, `game_data.h`).** `terrainTest`'s bit work is a 256-entry
  lookup table (`terrainTestResults`), and `testTerrainCollision` reads its two background bytes
  in one call to `cleanBackground_testTerrainAt(x, y, firstMask, secondMask)` instead of building
  a location and reading twice. About 1,040 cycles a call before, 625 after.

- **Drops (`drops_manager.c`, `drops_types.h`).** A falling drop no longer tests the background
  on every update: a table made from the real backgrounds when the cartridge is built says how many
  updates each spawn point falls, and the drop counts them down (`fallUpdatesLeft` instead of
  `collisionMask`; `drop_CollisionMasks` is gone). The spawn area and point are picked by
  `modulo`, which uses long division instead of subtraction loops (which took 1,000 to 6,000
  cycles a spawn). Smaller 8-bit fixes: the wiggle as if/else, the tick-tock flipped with `^= 1`,
  an 8-bit loop counter. The rope check at spawn still reads the background.

- **Ball (`ball.c`).** The ball's path depends only on its chamber and repeats every 635 updates
  (two trips: its fall counter carries over a respawn). A PC tool (`tools/ball_events.c`) runs the
  original `ball.c` in each ball chamber and records when its ground and wall tests hit; the game
  counts updates and looks the answers up. The ball's own physics is unchanged, so its variables
  match the original exactly. The collision mask tables are gone. About 2,040 cycles a frame
  before, 440 after.

- **Player collisions (`player_collisions.c`).** The player's box edges are worked out once a tick,
  and objects are tested with 8-bit compares (checked exhaustively to give the same answers for
  every position on the screen). Picking a pickup up is a function of its own, not inlined, called
  only when touching: it fixed a 157-byte stack frame that `-O3` made. The `object_*` globals are
  gone; the tick-tock is flipped with `^= 1` (`collisionTickTock`).

- **Chamber update (`rooms/chambers.c`).** Room timers are compared by their high byte (the limit
  is `$1000`; this relies on the 6809 storing the high byte first); the room number and the timer
  pointer are read once an update; `updateTimerText` takes the timer as a parameter.

- **Number text (`string_utils.c`).** `convertNumberToString` subtracts powers of ten instead of
  dividing 32-bit numbers: about 3.2KB of the C library gone, and a conversion takes 1,000 to 4,500
  cycles instead of about 51,700 (a whole frame's hitch on entering a room and on every pickup). It
  is compiled for size (`-Os`), as it doesn't run every frame.

- **Altogether,** the game logic went from about 10,800 cycles a frame to about 5,400.
