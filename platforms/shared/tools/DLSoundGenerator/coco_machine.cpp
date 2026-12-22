#include "coco_machine.h"

#include <algorithm>
#include <stdexcept>

#define CARTRIDGE_ROM_ADDRESS 0xc000
#define CARTRIDGE_ROM_SIZE 0x2000
#define CARTRIDGE_MIRROR_ADDRESS 0xe000
#define IO_START 0xff00
#define PIA0_END 0xff20
#define PIA1_END 0xff40
#define SAM_START 0xffc0
#define SAM_DISPLAY_OFFSET_START 0xffc6 // F0 to F6, a clear/set address pair each
#define SAM_DISPLAY_OFFSET_END 0xffd4
#define SAM_DISPLAY_OFFSET_UNIT 512
#define VECTORS_START 0xfff0

#define PIA_SOUND_ON 0x08          // $ff23 bit 3
#define PIA_MUX_SELECT 0x08        // $ff01 and $ff03 bit 3
#define PIA_FIELD_SYNC_IRQ_ON 0x01 // $ff03 bit 0
#define PIA_INTERRUPT_FLAG 0x80
#define PIA_CONTROL_WRITABLE 0x3f
#define PIA_CONTROL_AFTER_BASIC 0x34 // data registers selected, irqs off

#define RIGHT_BUTTON 0x01 // $ff00 bit 0
#define JOYSTICK_COMPARATOR 0x80 // $ff00 bit 7: the joystick is at or above the DAC
#define DAC_SHIFT 2 // $ff20 bits 2 to 7

// the mux picks the joystick axis the comparator sees, and the sound source. 0 is the DAC
#define MUX_RIGHT_X 0
#define MUX_RIGHT_Y 1

// where Color BASIC's vectors point, except reset, which goes straight to the cartridge
static const uint16_t interruptVectors[8] =
{
    0x0000, // $fff0 reserved
    0x0100, // swi3
    0x0103, // swi2
    0x010f, // firq
    0x010c, // irq
    0x0106, // swi
    0x0109, // nmi
    CARTRIDGE_ROM_ADDRESS // reset
};

CocoMachine::CocoMachine(const std::vector<uint8_t>& cartridgeRom)
    : cpu(*this)
{
    if (cartridgeRom.size() != CARTRIDGE_ROM_SIZE)
    {
        throw std::runtime_error("CocoMachine: the cartridge rom must be 8K");
    }

    std::copy(cartridgeRom.begin(), cartridgeRom.end(), m_memory.begin() + CARTRIDGE_ROM_ADDRESS);
    std::copy(cartridgeRom.begin(), cartridgeRom.end(), m_memory.begin() + CARTRIDGE_MIRROR_ADDRESS);

    m_pia0ControlA = PIA_CONTROL_AFTER_BASIC;
    m_pia0ControlB = PIA_CONTROL_AFTER_BASIC;
    m_pia1ControlB = PIA_CONTROL_AFTER_BASIC;

    cpu.reset();
}

uint8_t CocoMachine::analogMuxSelect() const
{
    uint8_t select = 0;

    if (m_pia0ControlA & PIA_MUX_SELECT)
    {
        select |= 1;
    }
    if (m_pia0ControlB & PIA_MUX_SELECT)
    {
        select |= 2;
    }

    return select;
}

void CocoMachine::updateInterruptLines()
{
    cpu.irqLine = m_fieldSyncFlag && (m_pia0ControlB & PIA_FIELD_SYNC_IRQ_ON);
}

// with the sound off, the output holds its last level. the joystick read turns it off, so a
// footstep lasts until the read turns it back on
void CocoMachine::updateSoundLevel()
{
    if (!(m_pia1ControlB & PIA_SOUND_ON))
    {
        return;
    }

    uint8_t level = 0;

    if (analogMuxSelect() == 0)
    {
        level = m_dacValue >> DAC_SHIFT;
    }

    if (soundChanges.empty() || soundChanges.back().level != level)
    {
        soundChanges.push_back({ m_cycle, level });
    }
}

uint16_t CocoMachine::screenAddress() const
{
    return static_cast<uint16_t>(m_samDisplayOffset * SAM_DISPLAY_OFFSET_UNIT);
}

uint8_t CocoMachine::read(uint16_t address)
{
    if (address < IO_START)
    {
        return m_memory[address];
    }

    if (address >= VECTORS_START)
    {
        uint16_t vector = interruptVectors[(address - VECTORS_START) / 2];
        return (address & 1) ? static_cast<uint8_t>(vector) : static_cast<uint8_t>(vector >> 8);
    }

    if (address < PIA0_END)
    {
        switch (address & 3)
        {
        case 0: // joystick comparator, buttons and keyboard rows. no keys are ever down
        {
            uint8_t value = 0x7f;

            if (buttonPressed)
            {
                value &= ~RIGHT_BUTTON;
            }

            uint8_t select = analogMuxSelect();
            uint8_t joystick = COCO_JOYSTICK_CENTER;

            if (select == MUX_RIGHT_X)
            {
                joystick = joystickX;
            }
            else if (select == MUX_RIGHT_Y)
            {
                joystick = joystickY;
            }

            if (joystick >= (m_dacValue >> DAC_SHIFT))
            {
                value |= JOYSTICK_COMPARATOR;
            }

            return value;
        }
        case 1:
            return m_pia0ControlA;
        case 2: // reading clears the field sync flag
            m_fieldSyncFlag = false;
            updateInterruptLines();
            return m_keyboardColumns;
        default:
            return static_cast<uint8_t>(m_pia0ControlB | (m_fieldSyncFlag ? PIA_INTERRUPT_FLAG : 0));
        }
    }

    if (address < PIA1_END)
    {
        switch (address & 3)
        {
        case 0:
            return m_dacValue;
        case 3:
            return m_pia1ControlB;
        default:
            return 0;
        }
    }

    // the SAM is write only, the CoCo 3 registers aren't there
    return 0xff;
}

void CocoMachine::write(uint16_t address, uint8_t value)
{
    if (address < CARTRIDGE_ROM_ADDRESS)
    {
        m_memory[address] = value;
        return;
    }

    if (address < IO_START)
    {
        return; // rom
    }

    if (address < PIA0_END)
    {
        switch (address & 3)
        {
        case 1:
            m_pia0ControlA = value & PIA_CONTROL_WRITABLE;
            updateSoundLevel();
            break;
        case 2:
            m_keyboardColumns = value;
            break;
        case 3:
            m_pia0ControlB = value & PIA_CONTROL_WRITABLE;
            updateInterruptLines();
            updateSoundLevel();
            break;
        }
        return;
    }

    if (address < PIA1_END)
    {
        switch (address & 3)
        {
        case 0:
            m_dacValue = value;
            updateSoundLevel();
            break;
        case 3:
            m_pia1ControlB = value & PIA_CONTROL_WRITABLE;
            updateSoundLevel();
            break;
        }
        return;
    }

    if (address >= SAM_DISPLAY_OFFSET_START && address < SAM_DISPLAY_OFFSET_END)
    {
        uint16_t bit = static_cast<uint16_t>(1 << ((address - SAM_DISPLAY_OFFSET_START) / 2));

        if (address & 1)
        {
            m_samDisplayOffset |= bit;
        }
        else
        {
            m_samDisplayOffset &= ~bit;
        }
    }

    // the other SAM bits and the CoCo 3 registers don't matter here
}

void CocoMachine::patchRom(uint16_t address, const std::vector<uint8_t>& bytes)
{
    std::copy(bytes.begin(), bytes.end(), m_memory.begin() + address);
}

void CocoMachine::runField()
{
    while (m_cycle < m_nextFieldSyncCycle)
    {
        m_cycle += cpu.step();
    }

    m_nextFieldSyncCycle += COCO_CYCLES_PER_FIELD;
    m_fieldSyncFlag = true;
    updateInterruptLines();
}
