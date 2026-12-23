// Compiles the real game/rooms/transitions.c. The Arduino build only picks up sources in the sketch
// folder and src\, and at the top level of a library, so each room source needs a stub.
// The path is relative to the sketch folder, not to this one: the build copies these into
// its own tree and resolves the include against -I<sketch folder>.
#include "../../game/rooms/transitions.c"
