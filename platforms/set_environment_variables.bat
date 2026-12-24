@echo off
rem Sets the user environment variables the platform build and run scripts need.
rem Edit the paths below to match your installs, then run this once.
rem Open a new command prompt (and restart Visual Studio) afterwards so the new values are picked up.

rem 3DO: the 3DO devkit folder, and the 4DO emulator
setx TDO_DEVKIT_PATH "C:\3do-devkit"
setx TDO_EMULATOR_PATH "C:\development\3do\4DO_1.3.2.4\4DO.exe"

rem 32X: the Chilly Willy 32X toolchain folder, as a path inside WSL, and the ares emulator (Gens plays no 32X sound)
setx DEV32X "/opt/toolchains/sega"
setx SEGA32X_EMULATOR_PATH "C:\development\emulators\ares-v148\ares.exe"

rem ColecoVision, Game Gear, Master System, SG-1000: the devkitSMS folder
setx DEVKITSMS_PATH "C:\development\sms\devkitSMS-custom"

rem ColecoVision, Game Gear, Master System, SG-1000: the SDCC 4.3.0 install folder
setx SDCC_PATH "C:\development\sms\sdcc-4.3.0"

rem Hands DEV32X to WSL, where the 32X builds
setx WSLENV "DEV32X"

rem ColecoVision: the Gearcoleco emulator
setx COLECOVISION_EMULATOR_PATH "C:\development\coleco\Gearcoleco-1.5.3-windows-x64\Gearcoleco.exe"

rem Game Gear, Master System, SG-1000: the Emulicious emulator
setx EMULICIOUS_PATH "C:\development\sms\emulicious\Emulicious.exe"

rem NES: the llvm-mos SDK folder, and the Mesen emulator
setx LLVM_MOS_PATH "C:\development\nes\llvm-mos-windows\llvm-mos"
setx NES_EMULATOR_PATH "C:\development\nes\emulators\Mesen_2.1.1_Windows\Mesen.exe"

rem Genesis: the SGDK folder, and the ares emulator
setx GDK_WIN "C:\development\genesis\SGDK"
setx GENESIS_EMULATOR_PATH "C:\development\emulators\ares-v148\ares.exe"

rem GBA: the devkitPro folder, and the mGBA emulator
setx DEVKITPRO_GBA "C:\devkitPro"
setx GBA_EMULATOR_PATH "C:\devkitPro\emulators\mGBA-0.10.5-win64\mGBA.exe"

rem Saturn: the saturnringlib folder (as an msys path, and as a windows path), and the Mednafen emulator
setx SRL_SDK_ROOT "/cygdrive/c/development/SaturnDev/SaturnRingLib_git/saturnringlib"
setx SRL_SDK_ROOT_WIN32 "C:\development\SaturnDev\SaturnRingLib_git\saturnringlib"
setx SATURN_EMULATOR_PATH "C:\development\SaturnDev\SaturnRingLib\emulators\mednafen\mednafen.exe"

rem CD-i: the CD-i SDK folder, the DOSBox folder (for mastering the disc), and the CD-i Emulator (kept in quotes, run.bat uses it as is)
setx CDI_SDK_PATH "C:\development\CDI\cdi-sdk-master"
setx CDI_DOSBOX_PATH "C:\development\CDI\DOSBox-0.74-3"
setx CDIEMU_PATH "\"C:\development\CDI\cdiemu-0.5.3-beta10\wcdiemu-v053b10.exe\""

rem CD-i: the psxavenc executable, used by build\generate.bat to pack the sound effects
setx PSXAVENC_PATH "C:\development\tools\psxavenc-windows\bin\psxavenc.exe"

rem Playdate: the Playdate SDK folder
setx PLAYDATE_SDK_PATH "%USERPROFILE%\Documents\PlaydateSDK"

rem Playdate: the ARM compiler's bin folder, used by the device build
setx PLAYDATE_ARM_GCC_PATH "C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.3 rel1\bin"

rem Dreamcast: the Redream emulator
setx DREAMCAST_EMULATOR_PATH "C:\Dropbox\DreamcastDev\Emulators\redream.x86_64-windows-v1.5.0\redream.exe"

rem NABU and NABU TCP: the z88dk folder, the emulators folder (nabu-mame\, marduk\) and the adapters folder
setx NABU_COMPILER "C:\development\NABU\z88dk"
setx NABU_EMULATORS "C:\development\NABU\emulators"
setx NABU_ADAPTERS "C:\development\NABU\adapters"

rem Vectrex: the VIDE folder (for its gcc6809 compiler and its emulator)
setx VECTREX_VIDE_FOLDER "C:\development\vectrex\vide\Vide.java"

rem Vectrex and Sord M5: MAME
setx MAME_EXE "C:\development\emulators\mame\mame.exe"

rem TI-99/4A: the folder holding the tms9900-gcc compiler (tms9900-gcc\) and the Classic99 emulator (classic99\)
setx TI99_TOOLS "C:\development\ti99"

rem MSX: the folder holding the SDCC 4.6 compiler (sdcc\) and the openMSX emulator (openmsx\)
setx MSX_TOOLS "C:\development\msx"

rem Atari 5200 and 400/800: the folder holding llvm-mos\ and the Altirra emulator (altirra\)
setx ATARI8BIT_TOOLS "C:\development\atari8bit"

rem Atari 7800: the folder holding llvm-mos\ and the A7800 emulator (a7800\)
setx ATARI7800_TOOLS "C:\development\atari7800"

rem ESP32 Cheap Yellow Display: the folder holding the Arduino CLI (arduino-cli\)
setx ESP32_CYD_TOOLS "C:\development\esp32"

rem Sord M5: the SDCC 4.6 folder
setx M5_SDCC_PATH "C:\development\msx\sdcc"

rem Windows (Classic and New): the SDL3 folder, used by the include and library paths
setx SDL3_PATH "C:\Dropbox\DownlandDev\Downland_C\SDL3-3.2.2"

pause
