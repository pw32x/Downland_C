"""Builds Downland for the Vectrex: out/downland.vec, a 32KB cartridge.

Steps:
  1. tools/vectrex_exporter.c is compiled (with gcc in WSL) and reads the Downland rom: the
     game's tables (resources.c/h) and the screens' clean backgrounds; tools/ball_events.c
     (also compiled in WSL, with the repository's game_8bit ball) works out the ball's terrain
     test answers from them (ball_events.c/h); tools/coco2ay.py makes the sound effects from the
     recordings in the repository's sounds folder (sound_data.c/h).
  2. tools/make_vectrex_data.py makes the rooms' vector lists and the chambers' collision maps.
  3. the game (game_vectrex, the port's own copy of game_8bit, where it is made faster for
     the Vectrex), source/ and the generated C files are compiled with gcc6809 (VIDE's PeerC
     setup), assembled with as6809 and linked with aslink, as VIDE does.
  4. The cartridge: the program (code, read-only data, then the initial values of the RAM
     variables, which the startup code copies), padded up to the collision maps, which end the
     32KB (COLLISION_REGION_ADDRESS, worked out from their size, is passed to the compiler).

Usage:  python build.py [output folder]       (default: out, in the platform folder)

The VECTREX_VIDE_FOLDER environment variable must be set to VIDE's folder.
"""

import glob
import os
import subprocess
import sys

PLATFORM_FOLDER = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOT_FOLDER = os.path.dirname(os.path.dirname(PLATFORM_FOLDER))
VIDE_FOLDER = os.environ.get("VECTREX_VIDE_FOLDER")
if not VIDE_FOLDER:
    sys.exit("build: set the VECTREX_VIDE_FOLDER environment variable to VIDE's folder")
COMPILER_FOLDER = os.path.join(VIDE_FOLDER, "C", "Win32", "bin")
LIBRARY_FOLDER = os.path.join(VIDE_FOLDER, "C", "PeerC", "vectrex", "lib")

CARTRIDGE_SIZE = 0x8000
CARTRIDGE_NAME = "downland.vec"      # .vec, the Vectrex cartridge extension
EMPTY_BYTE = 0xff

COMPILER_FLAGS = ["-O3", "-quiet", "-fomit-frame-pointer", "-msoft-reg-count=0", "-std=gnu99", "-fno-time-report"]
# files compiled for size (-Os) rather than speed: code that doesn't run every frame (the score
# and timer texts are made when they change), where -O3's copies of loops only take room
SIZE_OPTIMISED_SOURCES = {"string_utils.c"}
EXPORTER_SOURCES = ["platforms/vectrex/tools/vectrex_exporter.c", "game/resource_loader_buffer.c", "game/draw_utils.c",
                    "game/dl_rand.c", "game/checksum_utils.c"]


def fail(message):
    sys.exit("build: " + message)


# Prints the command, runs it, then prints whatever it printed (warnings included)
def run(command):
    print(subprocess.list2cmdline(command))
    result = subprocess.run(command, capture_output=True, text=True)
    output = (result.stdout + result.stderr).strip()
    if output:
        print(output)
    if result.returncode != 0:
        fail("failed: " + " ".join(command[:2]))
    return output


def wsl_path(path):
    path = os.path.abspath(path)
    return "/mnt/" + path[0].lower() + path[2:].replace("\\", "/")


def find_rom():
    for pattern in ("*.rom", "*.bin"):
        found = sorted(glob.glob(os.path.join(PLATFORM_FOLDER, "gamedata", pattern)))
        if found:
            return found[0]
    fail("no Downland rom (downland.rom or downland.bin) in the gamedata folder")


def make_ball_events(output_folder, generated_folder):
    """tools/ball_events.c runs the repository's game_8bit ball against each chamber's clean
    background and writes the answers of its terrain tests (ball_events.c/h, which
    game_vectrex/ball.c looks up). ball.c is compiled on its own, so that only its calls of the terrain
    test go through the tool's recorder."""
    original_game = wsl_path(os.path.join(ROOT_FOLDER, "game_8bit"))
    generated = wsl_path(generated_folder)
    tool = wsl_path(os.path.join(output_folder, "ball_events"))
    ball_object = wsl_path(os.path.join(output_folder, "ball_events_ball.o"))
    flags = "-O1 -std=gnu11 -w -I%s -I%s" % (original_game, generated)
    run(["wsl", "-e", "bash", "-c",
         "gcc %s -DtestTerrainCollision=recordedTerrainTest -c %s/ball.c -o %s && "
         "gcc %s -o %s %s %s %s/physics_utils.c %s/resources.c" %
         (flags, original_game, ball_object,
          flags, tool, wsl_path(os.path.join(PLATFORM_FOLDER, "tools", "ball_events.c")), ball_object, original_game, generated)])
    run(["wsl", "-e", tool, wsl_path(os.path.join(generated_folder, "clean_backgrounds.bin")), generated])


def make_data(output_folder, generated_folder):
    exporter = os.path.join(output_folder, "vectrex_exporter")
    sources = " ".join(wsl_path(os.path.join(ROOT_FOLDER, source)) for source in EXPORTER_SOURCES)
    run(["wsl", "-e", "bash", "-c", "gcc -O1 -std=gnu11 -w -I%s -o %s %s" % (wsl_path(os.path.join(ROOT_FOLDER, "game")), wsl_path(exporter), sources)])
    run(["wsl", "-e", wsl_path(exporter), wsl_path(find_rom()), wsl_path(generated_folder)])
    make_ball_events(output_folder, generated_folder)
    # the sound effects, from the recordings in the repository's sounds folder
    run([sys.executable, os.path.join(PLATFORM_FOLDER, "tools", "coco2ay.py"),
         os.path.join(ROOT_FOLDER, "sounds"), generated_folder])
    # -B: no __pycache__ folder for the vector_lists.py it imports
    run([sys.executable, "-B", os.path.join(PLATFORM_FOLDER, "tools", "make_vectrex_data.py"), find_rom(),
         os.path.join(generated_folder, "clean_backgrounds.bin"),
         os.path.join(generated_folder, "player_sprites.bin"), generated_folder])


def compile_sources(generated_folder, object_folder, collision_region_address):
    game_folder = os.path.join(PLATFORM_FOLDER, "game_vectrex")
    source_folders = [game_folder, os.path.join(game_folder, "rooms"), os.path.join(PLATFORM_FOLDER, "source"), generated_folder]
    includes = ["-I" + folder for folder in source_folders]
    objects = []
    for folder in source_folders:
        for source in sorted(glob.glob(os.path.join(folder, "*.c"))):
            name = os.path.splitext(os.path.basename(source))[0]
            assembly = os.path.join(object_folder, name + ".s")
            relocatable = os.path.join(object_folder, name + ".rel")
            flags = [("-Os" if flag == "-O3" and os.path.basename(source) in SIZE_OPTIMISED_SOURCES else flag)
                     for flag in COMPILER_FLAGS]
            run([os.path.join(COMPILER_FOLDER, "gcc6809.exe")] + flags
                + ["-DCOLLISION_REGION_ADDRESS=0x%x" % collision_region_address]
                + includes + [source, "-o", assembly])
            run([os.path.join(COMPILER_FOLDER, "as6809.exe"), "-x", "-p", "-l", "-o", "-y", "-g", relocatable, assembly])
            objects.append(relocatable)
        # routines written in assembly (source/line_drawing.s)
        for source in sorted(glob.glob(os.path.join(folder, "*.s"))):
            name = os.path.splitext(os.path.basename(source))[0]
            relocatable = os.path.join(object_folder, name + ".rel")
            run([os.path.join(COMPILER_FOLDER, "as6809.exe"), "-x", "-p", "-l", "-o", "-y", "-g", relocatable, source])
            objects.append(relocatable)
    return objects


def link(objects, object_folder):
    program = os.path.join(object_folder, "downland.s19")
    run([os.path.join(COMPILER_FOLDER, "aslink.exe"), "-n", "-m", "-u", "-w", "-s", "-k", LIBRARY_FOLDER + "\\",
         "-l", "rum.lib", "-l", "libgcc.lib", "-l", "gcc.lib", "-l", "assert.lib",
         program, os.path.join(LIBRARY_FOLDER, "crt0.rel")] + objects)

    rom_binary = os.path.join(object_folder, "downland_rom.bin")
    ram_binary = os.path.join(object_folder, "downland_ram.bin")
    run([os.path.join(COMPILER_FOLDER, "srec2bin.exe"), "-q", os.path.join(object_folder, "downland_rom.s19"), rom_binary])
    image = open(rom_binary, "rb").read()
    ram_records = os.path.join(object_folder, "downland_ram.s19")
    if os.path.exists(ram_records):
        run([os.path.join(COMPILER_FOLDER, "srec2bin.exe"), "-q", "-o", "-0xc880", ram_records, ram_binary])
        image += open(ram_binary, "rb").read()
    return image


def ram_used(object_folder):
    with open(os.path.join(object_folder, "downland.map")) as link_map:
        for line in link_map:
            parts = line.split()
            if len(parts) >= 4 and parts[0] == ".bss" and parts[2] == "=" or (len(parts) > 4 and parts[0] == ".bss"):
                return int(parts[2], 16) if parts[2] != "=" else int(parts[3].rstrip("."))
    return -1


def main():
    output_folder = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(PLATFORM_FOLDER, "out"))
    generated_folder = os.path.join(output_folder, "generated")
    object_folder = os.path.join(output_folder, "objects")
    for folder in (output_folder, generated_folder, object_folder):
        os.makedirs(folder, exist_ok=True)
    for old_file in glob.glob(os.path.join(object_folder, "*")):
        os.remove(old_file)

    make_data(output_folder, generated_folder)
    # the collision maps end the cartridge; the program goes below them
    collision_region = open(os.path.join(generated_folder, "collision_maps.bin"), "rb").read()
    collision_region_address = CARTRIDGE_SIZE - len(collision_region)
    image = link(compile_sources(generated_folder, object_folder, collision_region_address), object_folder)
    if len(image) > collision_region_address:
        fail("the program is %d bytes, more than the %d below the collision maps" % (len(image), collision_region_address))

    cartridge = image.ljust(collision_region_address, bytes([EMPTY_BYTE])) + collision_region
    with open(os.path.join(output_folder, CARTRIDGE_NAME), "wb") as output:
        output.write(cartridge)
    print("program %d bytes (%d free below the collision maps at $%04X); cartridge %s" %
          (len(image), collision_region_address - len(image), collision_region_address, os.path.join(output_folder, CARTRIDGE_NAME)))


if __name__ == "__main__":
    main()
