#ifndef COCO_MACHINE_INCLUDE_H
#define COCO_MACHINE_INCLUDE_H

#include "cpu6809.h"

#include <array>
#include <cstdint>
#include <vector>

#define COCO_CYCLES_PER_SECOND 894886
#define COCO_CYCLES_PER_FIELD 14934 // 262 lines * 57 cycles
#define COCO_SCREEN_WIDTH 256
#define COCO_SCREEN_HEIGHT 192
#define COCO_SCREEN_PITCH 32 // bytes per row
#define COCO_JOYSTICK_CENTER 32
#define COCO_JOYSTICK_MAXIMUM 63

// a Color Computer with only what Downland uses: ram, the cartridge rom, the PIAs with the
// joystick and the 6 bit DAC, and the field sync interrupt. no BASIC rom: the vectors point
// where BASIC's would.
class CocoMachine : public Cpu6809::Bus
{
public:
    // the sound output changed to level (0 to 63) at this cycle
    struct SoundChange
    {
        uint64_t cycle;
        uint8_t level;
    };

    explicit CocoMachine(const std::vector<uint8_t>& cartridgeRom);

    uint8_t read(uint16_t address) override;
    void write(uint16_t address, uint8_t value) override;

    // runs until the next field sync
    void runField();

    // changes the machine's copy of the rom
    void patchRom(uint16_t address, const std::vector<uint8_t>& bytes);

    uint64_t cycle() const { return m_cycle; }

    // the right joystick, player one's
    uint8_t joystickX = COCO_JOYSTICK_CENTER;
    uint8_t joystickY = COCO_JOYSTICK_CENTER;
    bool buttonPressed = false;

    std::vector<SoundChange> soundChanges;

    // the 1bpp screen the SAM points at
    uint16_t screenAddress() const;
    const uint8_t* memory() const { return m_memory.data(); }

    Cpu6809 cpu;

private:
    std::array<uint8_t, 0x10000> m_memory = {};
    uint64_t m_cycle = 0;
    uint64_t m_nextFieldSyncCycle = COCO_CYCLES_PER_FIELD;

    uint8_t m_keyboardColumns = 0xff; // $ff02 written
    uint8_t m_pia0ControlA = 0;       // $ff01: bit 3 is the analog mux's low select
    uint8_t m_pia0ControlB = 0;       // $ff03: bit 0 field sync irq on, bit 3 mux high select
    bool m_fieldSyncFlag = false;     // $ff03 bit 7, cleared by reading $ff02
    uint8_t m_dacValue = 0;           // $ff20
    uint8_t m_pia1ControlB = 0;       // $ff23: bit 3 sound on
    uint16_t m_samDisplayOffset = 0;  // the SAM's F0-F6 bits

    uint8_t analogMuxSelect() const;
    void updateInterruptLines();
    void updateSoundLevel();
};

#endif
