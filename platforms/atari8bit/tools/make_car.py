"""Adds the 16 byte CAR header so emulators know the cart type.

Usage:  python make_car.py <cartridge type> <cartridge image> <car file>

"CART", the type number, the byte sum, all big endian, then 4 zeros.
"""

import sys

# name: (CAR type, image size)
CARTRIDGE_TYPES = {
    "atari5200": (4, 32 * 1024),        # 5200, 32 KB
    "megacart64": (28, 64 * 1024),      # MegaCart, 64 KB
}


def fail(message):
    print("make_car: " + message, file=sys.stderr)
    sys.exit(1)


def main():
    if len(sys.argv) != 4:
        fail("usage: make_car.py <cartridge type> <cartridge image> <car file>")

    type_name, image_path, car_path = sys.argv[1:]
    if type_name not in CARTRIDGE_TYPES:
        fail("unknown cartridge type '%s'; known types: %s" % (type_name, ", ".join(CARTRIDGE_TYPES)))
    type_number, expected_size = CARTRIDGE_TYPES[type_name]

    with open(image_path, "rb") as file:
        image = file.read()
    if len(image) != expected_size:
        fail("the cartridge image is %d bytes, not %d" % (len(image), expected_size))

    checksum = sum(image) & 0xFFFFFFFF
    header = b"CART" + type_number.to_bytes(4, "big") + checksum.to_bytes(4, "big") + bytes(4)

    with open(car_path, "wb") as file:
        file.write(header + image)


if __name__ == "__main__":
    main()
