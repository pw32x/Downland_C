"""Adds (or updates) a cartridge in VIDE's cartridge list, so that VIDE can start it from the
command line with -gc=<name> (VIDE can't load a cartridge file given on the command line). The
list is VIDE's xml/CartridgeProperties.xml; the first time, a copy of it is kept as
CartridgeProperties.xml.before_downland.

Usage: vide_cartridge.py <VIDE folder> <cartridge name> <cartridge file>"""
import os
import re
import shutil
import sys
from xml.sax.saxutils import escape

ENTRY_TEMPLATE = """\t<CartridgeProperties>
\t\t<Class>Cartridge</Class>
\t\t<Name>{name}</Name>
\t\t<CartName>{name}</CartName>
\t\t<Author></Author>
\t\t<Year></Year>
\t\t<CRC>0</CRC>
\t\t<TypeFlags>0</TypeFlags>
\t\t<FullFilenames>
\t\t\t<FullFilename>{file}</FullFilename>
\t\t</FullFilenames>
\t\t<Information></Information>
\t\t<Cheats></Cheats>
\t\t<Eastereggs></Eastereggs>
\t\t<Homepage></Homepage>
\t\t<InstructionFile></InstructionFile>
\t\t<FrontImage></FrontImage>
\t\t<BackImage></BackImage>
\t\t<Overlay></Overlay>
\t\t<InGameImage></InGameImage>
\t\t<Critic></Critic>
\t\t<Other></Other>
\t\t<BinaryLink></BinaryLink>
\t\t<Licence></Licence>
\t\t<CopyrightType></CopyrightType>
\t\t<PDFLink></PDFLink>
\t\t<PDFFile></PDFFile>
\t\t<CartridgeImage></CartridgeImage>
\t\t<Homebrew>true</Homebrew>
\t\t<Demo>false</Demo>
\t\t<Snippet>false</Snippet>
\t\t<CompleteGame>false</CompleteGame>
\t\t<extremeVecFileImage></extremeVecFileImage>
\t\t<WheelName></WheelName>
\t\t<ConfigOverwrite>false</ConfigOverwrite>
\t\t<CF_AutoSync>true</CF_AutoSync>
\t\t<CF_AllowROMWrite>false</CF_AllowROMWrite>
\t\t<CF_ROM_PC_BreakPoints>false</CF_ROM_PC_BreakPoints>
\t\t<CF_IntegratorMaxX>40000</CF_IntegratorMaxX>
\t\t<CF_IntegratorMaxY>39000</CF_IntegratorMaxY>
\t\t<CF_OverlayThreshold>0.0</CF_OverlayThreshold>
\t\t<CF_DotdwellDivisor>0</CF_DotdwellDivisor>
\t</CartridgeProperties>
"""
LIST_END = "</AllCartridgeProperties>"


def main():
    vide_folder, name, cartridge_file = sys.argv[1], sys.argv[2], os.path.abspath(sys.argv[3])
    list_path = os.path.join(vide_folder, "xml", "CartridgeProperties.xml")
    backup_path = list_path + ".before_downland"
    if not os.path.exists(backup_path):
        shutil.copyfile(list_path, backup_path)

    # the list isn't all valid UTF-8, so it is read and written byte for byte (latin-1)
    with open(list_path, encoding="latin-1", newline="") as list_file:
        cartridge_list = list_file.read()

    entry = ENTRY_TEMPLATE.format(name=escape(name), file=escape(cartridge_file))
    entry_pattern = re.compile(r"\t<CartridgeProperties>\s*<Class>Cartridge</Class>\s*<Name>%s</Name>.*?</CartridgeProperties>\n"
                               % re.escape(escape(name)), re.S)
    if entry_pattern.search(cartridge_list):
        cartridge_list = entry_pattern.sub(lambda match: entry, cartridge_list, count=1)
    else:
        cartridge_list = cartridge_list.replace(LIST_END, entry + LIST_END, 1)

    with open(list_path, "w", encoding="latin-1", newline="") as list_file:
        list_file.write(cartridge_list)


if __name__ == "__main__":
    main()
