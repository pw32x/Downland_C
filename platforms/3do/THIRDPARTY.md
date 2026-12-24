# Downland_C: 3DO third party files

The repository's LICENSE (MIT) covers the Downland_C source only. The files listed
here came from somewhere else and are not covered by it.

## 3DO system software

`cd_contents/System/` holds 130 files of 3DO system software: the kernel
(`Kernel/boot_code`, `misc_code`, `os_code`), the folios, the `cport*.rom` controller
port drivers, the CL450 FMV microcode, the language files, the shell programs under
`Programs/` and the whole DSP instrument set under `Audio/dsp/`. `cd_contents/rom_tags`
and `cd_contents/signatures` are the boot structures that go with them.

These come from the 3DO SDK (Portfolio OS 2.5), by way of the 3DO devkit
(https://github.com/trapexit/3do-devkit). A bootable 3DO disc will not start without
them, which is why they are here.

`cd_contents/AppStartup` is the devkit's startup script template, kept as it ships with
the comment links to 3dodev.com. `cd_contents/Art/3do_logo_unpacked.cel` is the 3DO
logo CEL from the devkit. Nothing in the port draws it.

Copyright The 3DO Company. No licence ships with these files, and no public grant for
redistributing them has been found. They are here as SDK redistributables, the way every
other homebrew 3DO disc carries them.
