#include "cpu6809.h"

#include <format>
#include <stdexcept>

// condition code bits
#define FLAG_CARRY 0x01
#define FLAG_OVERFLOW 0x02
#define FLAG_ZERO 0x04
#define FLAG_NEGATIVE 0x08
#define FLAG_IRQ_MASK 0x10
#define FLAG_HALF_CARRY 0x20
#define FLAG_FIRQ_MASK 0x40
#define FLAG_ENTIRE 0x80 // everything was pushed, so rti pulls everything

#define VECTOR_SWI3 0xfff2
#define VECTOR_SWI2 0xfff4
#define VECTOR_FIRQ 0xfff6
#define VECTOR_IRQ 0xfff8
#define VECTOR_SWI 0xfffa
#define VECTOR_RESET 0xfffe

#define CYCLES_IRQ 19
#define CYCLES_FIRQ 10
#define CYCLES_WAITING 1 // cwai or sync, waiting for an interrupt

#define ADDRESSING_IMMEDIATE 0
#define ADDRESSING_DIRECT 1
#define ADDRESSING_INDEXED 2
#define ADDRESSING_EXTENDED 3

#define ILLEGAL 0

// cycles for each page 1 opcode, before indexed addressing and push/pull extras
static const uint8_t page1Cycles[256] =
{
    // 0   1  2  3  4  5  6  7  8  9  a  b  c  d  e  f
       6,  0, 0, 6, 6, 0, 6, 6, 6, 6, 6, 0, 6, 6, 3, 6,  // 0x
       0,  0, 2, 4, 0, 0, 5, 9, 0, 2, 3, 0, 3, 2, 8, 6,  // 1x
       3,  3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,  // 2x
       4,  4, 4, 4, 5, 5, 5, 5, 0, 5, 3, 6,20,11, 0,19,  // 3x
       2,  0, 0, 2, 2, 0, 2, 2, 2, 2, 2, 0, 2, 2, 0, 2,  // 4x
       2,  0, 0, 2, 2, 0, 2, 2, 2, 2, 2, 0, 2, 2, 0, 2,  // 5x
       6,  0, 0, 6, 6, 0, 6, 6, 6, 6, 6, 0, 6, 6, 3, 6,  // 6x
       7,  0, 0, 7, 7, 0, 7, 7, 7, 7, 7, 0, 7, 7, 4, 7,  // 7x
       2,  2, 2, 4, 2, 2, 2, 0, 2, 2, 2, 2, 4, 7, 3, 0,  // 8x
       4,  4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 6, 7, 5, 5,  // 9x
       4,  4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 6, 7, 5, 5,  // ax
       5,  5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 5, 7, 8, 6, 6,  // bx
       2,  2, 2, 4, 2, 2, 2, 0, 2, 2, 2, 2, 3, 0, 3, 0,  // cx
       4,  4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,  // dx
       4,  4, 4, 6, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5,  // ex
       5,  5, 5, 7, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6   // fx
};

Cpu6809::Cpu6809(Bus& bus)
    : m_bus(bus)
{
}

void Cpu6809::reset()
{
    directPage = 0;
    conditionCodes = FLAG_IRQ_MASK | FLAG_FIRQ_MASK;
    m_waitState = WaitState_None;
    programCounter = read16(VECTOR_RESET);
}

uint16_t Cpu6809::accumulatorD() const
{
    return static_cast<uint16_t>((accumulatorA << 8) | accumulatorB);
}

void Cpu6809::setAccumulatorD(uint16_t value)
{
    accumulatorA = static_cast<uint8_t>(value >> 8);
    accumulatorB = static_cast<uint8_t>(value);
}

uint8_t Cpu6809::read8(uint16_t address)
{
    return m_bus.read(address);
}

uint16_t Cpu6809::read16(uint16_t address)
{
    uint8_t high = read8(address);
    uint8_t low = read8(static_cast<uint16_t>(address + 1));
    return static_cast<uint16_t>((high << 8) | low);
}

void Cpu6809::write8(uint16_t address, uint8_t value)
{
    m_bus.write(address, value);
}

void Cpu6809::write16(uint16_t address, uint16_t value)
{
    write8(address, static_cast<uint8_t>(value >> 8));
    write8(static_cast<uint16_t>(address + 1), static_cast<uint8_t>(value));
}

uint8_t Cpu6809::fetch8()
{
    return read8(programCounter++);
}

uint16_t Cpu6809::fetch16()
{
    uint16_t value = read16(programCounter);
    programCounter += 2;
    return value;
}

void Cpu6809::push8(uint16_t& stackPointer, uint8_t value)
{
    stackPointer--;
    write8(stackPointer, value);
}

void Cpu6809::push16(uint16_t& stackPointer, uint16_t value)
{
    push8(stackPointer, static_cast<uint8_t>(value));
    push8(stackPointer, static_cast<uint8_t>(value >> 8));
}

uint8_t Cpu6809::pull8(uint16_t& stackPointer)
{
    uint8_t value = read8(stackPointer);
    stackPointer++;
    return value;
}

uint16_t Cpu6809::pull16(uint16_t& stackPointer)
{
    uint8_t high = pull8(stackPointer);
    uint8_t low = pull8(stackPointer);
    return static_cast<uint16_t>((high << 8) | low);
}

// what swi, irq and cwai push
void Cpu6809::pushEverything()
{
    pushRegisters(systemStack, userStack, 0xff);
}

// pshs / pshu. returns the extra cycle per byte pushed
int Cpu6809::pushRegisters(uint16_t& stackPointer, uint16_t& otherStackPointer, uint8_t registerMask)
{
    int cycles = 0;

    if (registerMask & 0x80)
    {
        push16(stackPointer, programCounter);
        cycles += 2;
    }
    if (registerMask & 0x40)
    {
        push16(stackPointer, otherStackPointer);
        cycles += 2;
    }
    if (registerMask & 0x20)
    {
        push16(stackPointer, indexY);
        cycles += 2;
    }
    if (registerMask & 0x10)
    {
        push16(stackPointer, indexX);
        cycles += 2;
    }
    if (registerMask & 0x08)
    {
        push8(stackPointer, directPage);
        cycles++;
    }
    if (registerMask & 0x04)
    {
        push8(stackPointer, accumulatorB);
        cycles++;
    }
    if (registerMask & 0x02)
    {
        push8(stackPointer, accumulatorA);
        cycles++;
    }
    if (registerMask & 0x01)
    {
        push8(stackPointer, conditionCodes);
        cycles++;
    }

    return cycles;
}

// puls / pulu, in the opposite order
int Cpu6809::pullRegisters(uint16_t& stackPointer, uint16_t& otherStackPointer, uint8_t registerMask)
{
    int cycles = 0;

    if (registerMask & 0x01)
    {
        conditionCodes = pull8(stackPointer);
        cycles++;
    }
    if (registerMask & 0x02)
    {
        accumulatorA = pull8(stackPointer);
        cycles++;
    }
    if (registerMask & 0x04)
    {
        accumulatorB = pull8(stackPointer);
        cycles++;
    }
    if (registerMask & 0x08)
    {
        directPage = pull8(stackPointer);
        cycles++;
    }
    if (registerMask & 0x10)
    {
        indexX = pull16(stackPointer);
        cycles += 2;
    }
    if (registerMask & 0x20)
    {
        indexY = pull16(stackPointer);
        cycles += 2;
    }
    if (registerMask & 0x40)
    {
        otherStackPointer = pull16(stackPointer);
        cycles += 2;
    }
    if (registerMask & 0x80)
    {
        programCounter = pull16(stackPointer);
        cycles += 2;
    }

    return cycles;
}

uint16_t Cpu6809::directAddress()
{
    return static_cast<uint16_t>((directPage << 8) | fetch8());
}

uint16_t Cpu6809::extendedAddress()
{
    return fetch16();
}

uint16_t& Cpu6809::indexRegister(uint8_t postByte)
{
    switch ((postByte >> 5) & 0x03)
    {
    case 0:
        return indexX;
    case 1:
        return indexY;
    case 2:
        return userStack;
    default:
        return systemStack;
    }
}

// decodes the post byte, adding the mode's extra cycles
uint16_t Cpu6809::indexedAddress(int& cycles)
{
    uint16_t opcodeAddress = static_cast<uint16_t>(programCounter - 1);
    uint8_t postByte = fetch8();
    uint16_t& indexValue = indexRegister(postByte);

    // 5 bit offset, never indirect
    if ((postByte & 0x80) == 0)
    {
        int offset = postByte & 0x1f;
        if (offset & 0x10)
        {
            offset -= 0x20;
        }

        cycles += 1;
        return static_cast<uint16_t>(indexValue + offset);
    }

    bool isIndirect = (postByte & 0x10) != 0;
    uint16_t address = 0;

    switch (postByte & 0x0f)
    {
    case 0x00: // ,r+
        address = indexValue;
        indexValue += 1;
        cycles += 2;
        break;
    case 0x01: // ,r++
        address = indexValue;
        indexValue += 2;
        cycles += 3;
        break;
    case 0x02: // ,-r
        indexValue -= 1;
        address = indexValue;
        cycles += 2;
        break;
    case 0x03: // ,--r
        indexValue -= 2;
        address = indexValue;
        cycles += 3;
        break;
    case 0x04: // ,r
        address = indexValue;
        break;
    case 0x05: // b,r
        address = static_cast<uint16_t>(indexValue + static_cast<int8_t>(accumulatorB));
        cycles += 1;
        break;
    case 0x06: // a,r
        address = static_cast<uint16_t>(indexValue + static_cast<int8_t>(accumulatorA));
        cycles += 1;
        break;
    case 0x08: // 8 bit offset,r
        address = static_cast<uint16_t>(indexValue + static_cast<int8_t>(fetch8()));
        cycles += 1;
        break;
    case 0x09: // 16 bit offset,r
        address = static_cast<uint16_t>(indexValue + fetch16());
        cycles += 4;
        break;
    case 0x0b: // d,r
        address = static_cast<uint16_t>(indexValue + accumulatorD());
        cycles += 4;
        break;
    case 0x0c: // 8 bit offset,pcr
    {
        int8_t offset = static_cast<int8_t>(fetch8());
        address = static_cast<uint16_t>(programCounter + offset);
        cycles += 1;
        break;
    }
    case 0x0d: // 16 bit offset,pcr
    {
        uint16_t offset = fetch16();
        address = static_cast<uint16_t>(programCounter + offset);
        cycles += 5;
        break;
    }
    case 0x0f: // [address], only as indirect
        if (!isIndirect)
        {
            illegalOpcode(postByte, opcodeAddress);
        }
        address = fetch16();
        cycles += 2;
        break;
    default:
        illegalOpcode(postByte, opcodeAddress);
        break;
    }

    if (isIndirect)
    {
        address = read16(address);
        cycles += 3;
    }

    return address;
}

uint16_t Cpu6809::operandAddress(int addressingMode, int& cycles)
{
    switch (addressingMode)
    {
    case ADDRESSING_DIRECT:
        return directAddress();
    case ADDRESSING_INDEXED:
        return indexedAddress(cycles);
    default:
        return extendedAddress();
    }
}

void Cpu6809::setFlag(uint8_t flag, bool isSet)
{
    if (isSet)
    {
        conditionCodes |= flag;
    }
    else
    {
        conditionCodes &= ~flag;
    }
}

void Cpu6809::setNegativeAndZero8(uint8_t value)
{
    setFlag(FLAG_NEGATIVE, (value & 0x80) != 0);
    setFlag(FLAG_ZERO, value == 0);
}

void Cpu6809::setNegativeAndZero16(uint16_t value)
{
    setFlag(FLAG_NEGATIVE, (value & 0x8000) != 0);
    setFlag(FLAG_ZERO, value == 0);
}

uint8_t Cpu6809::add8(uint8_t left, uint8_t right, uint8_t carryIn)
{
    unsigned int result = left + right + carryIn;
    uint8_t result8 = static_cast<uint8_t>(result);

    setFlag(FLAG_HALF_CARRY, ((left ^ right ^ result) & 0x10) != 0);
    setFlag(FLAG_CARRY, (result & 0x100) != 0);
    setFlag(FLAG_OVERFLOW, (~(left ^ right) & (left ^ result) & 0x80) != 0);
    setNegativeAndZero8(result8);

    return result8;
}

uint8_t Cpu6809::subtract8(uint8_t left, uint8_t right, uint8_t carryIn)
{
    unsigned int result = static_cast<unsigned int>(left) - right - carryIn;
    uint8_t result8 = static_cast<uint8_t>(result);

    setFlag(FLAG_CARRY, (result & 0x100) != 0); // borrow
    setFlag(FLAG_OVERFLOW, ((left ^ right) & (left ^ result) & 0x80) != 0);
    setNegativeAndZero8(result8);

    return result8;
}

uint16_t Cpu6809::add16(uint16_t left, uint16_t right)
{
    unsigned int result = static_cast<unsigned int>(left) + right;
    uint16_t result16 = static_cast<uint16_t>(result);

    setFlag(FLAG_CARRY, (result & 0x10000) != 0);
    setFlag(FLAG_OVERFLOW, (~(left ^ right) & (left ^ result) & 0x8000) != 0);
    setNegativeAndZero16(result16);

    return result16;
}

uint16_t Cpu6809::subtract16(uint16_t left, uint16_t right)
{
    unsigned int result = static_cast<unsigned int>(left) - right;
    uint16_t result16 = static_cast<uint16_t>(result);

    setFlag(FLAG_CARRY, (result & 0x10000) != 0);
    setFlag(FLAG_OVERFLOW, ((left ^ right) & (left ^ result) & 0x8000) != 0);
    setNegativeAndZero16(result16);

    return result16;
}

// neg, com, lsr, ror, asr, asl, rol, dec, inc, tst, clr. the operation is the opcode's low nibble
uint8_t Cpu6809::readModifyWrite(uint8_t operation, uint8_t value)
{
    uint8_t carry = conditionCodes & FLAG_CARRY;
    uint8_t result = value;

    switch (operation)
    {
    case 0x0: // neg
        result = subtract8(0, value, 0);
        break;
    case 0x3: // com
        result = static_cast<uint8_t>(~value);
        setNegativeAndZero8(result);
        setFlag(FLAG_OVERFLOW, false);
        setFlag(FLAG_CARRY, true);
        break;
    case 0x4: // lsr
        result = static_cast<uint8_t>(value >> 1);
        setFlag(FLAG_CARRY, (value & 0x01) != 0);
        setNegativeAndZero8(result);
        break;
    case 0x6: // ror
        result = static_cast<uint8_t>((value >> 1) | (carry << 7));
        setFlag(FLAG_CARRY, (value & 0x01) != 0);
        setNegativeAndZero8(result);
        break;
    case 0x7: // asr
        result = static_cast<uint8_t>((value >> 1) | (value & 0x80));
        setFlag(FLAG_CARRY, (value & 0x01) != 0);
        setNegativeAndZero8(result);
        break;
    case 0x8: // asl
        result = static_cast<uint8_t>(value << 1);
        setFlag(FLAG_CARRY, (value & 0x80) != 0);
        setFlag(FLAG_OVERFLOW, ((value ^ result) & 0x80) != 0);
        setNegativeAndZero8(result);
        break;
    case 0x9: // rol
        result = static_cast<uint8_t>((value << 1) | carry);
        setFlag(FLAG_CARRY, (value & 0x80) != 0);
        setFlag(FLAG_OVERFLOW, ((value ^ result) & 0x80) != 0);
        setNegativeAndZero8(result);
        break;
    case 0xa: // dec
        result = static_cast<uint8_t>(value - 1);
        setFlag(FLAG_OVERFLOW, value == 0x80);
        setNegativeAndZero8(result);
        break;
    case 0xc: // inc
        result = static_cast<uint8_t>(value + 1);
        setFlag(FLAG_OVERFLOW, value == 0x7f);
        setNegativeAndZero8(result);
        break;
    case 0xd: // tst
        setFlag(FLAG_OVERFLOW, false);
        setNegativeAndZero8(value);
        break;
    case 0xf: // clr
        result = 0;
        conditionCodes &= ~(FLAG_NEGATIVE | FLAG_OVERFLOW | FLAG_CARRY);
        conditionCodes |= FLAG_ZERO;
        break;
    }

    return result;
}

// the condition in the low nibble of a branch opcode
bool Cpu6809::branchTaken(uint8_t opcode) const
{
    bool carry = (conditionCodes & FLAG_CARRY) != 0;
    bool overflow = (conditionCodes & FLAG_OVERFLOW) != 0;
    bool zero = (conditionCodes & FLAG_ZERO) != 0;
    bool negative = (conditionCodes & FLAG_NEGATIVE) != 0;

    switch (opcode & 0x0f)
    {
    case 0x0: // bra
        return true;
    case 0x1: // brn
        return false;
    case 0x2: // bhi
        return !carry && !zero;
    case 0x3: // bls
        return carry || zero;
    case 0x4: // bcc
        return !carry;
    case 0x5: // bcs
        return carry;
    case 0x6: // bne
        return !zero;
    case 0x7: // beq
        return zero;
    case 0x8: // bvc
        return !overflow;
    case 0x9: // bvs
        return overflow;
    case 0xa: // bpl
        return !negative;
    case 0xb: // bmi
        return negative;
    case 0xc: // bge
        return negative == overflow;
    case 0xd: // blt
        return negative != overflow;
    case 0xe: // bgt
        return !zero && negative == overflow;
    default: // ble
        return zero || negative != overflow;
    }
}

// tfr and exg register codes
uint16_t Cpu6809::readRegister(uint8_t registerCode) const
{
    switch (registerCode)
    {
    case 0x0:
        return accumulatorD();
    case 0x1:
        return indexX;
    case 0x2:
        return indexY;
    case 0x3:
        return userStack;
    case 0x4:
        return systemStack;
    case 0x5:
        return programCounter;
    case 0x8:
        return static_cast<uint16_t>(0xff00 | accumulatorA);
    case 0x9:
        return static_cast<uint16_t>(0xff00 | accumulatorB);
    case 0xa:
        return static_cast<uint16_t>(0xff00 | conditionCodes);
    case 0xb:
        return static_cast<uint16_t>(0xff00 | directPage);
    default:
        return 0xffff;
    }
}

void Cpu6809::writeRegister(uint8_t registerCode, uint16_t value)
{
    switch (registerCode)
    {
    case 0x0:
        setAccumulatorD(value);
        break;
    case 0x1:
        indexX = value;
        break;
    case 0x2:
        indexY = value;
        break;
    case 0x3:
        userStack = value;
        break;
    case 0x4:
        systemStack = value;
        break;
    case 0x5:
        programCounter = value;
        break;
    case 0x8:
        accumulatorA = static_cast<uint8_t>(value);
        break;
    case 0x9:
        accumulatorB = static_cast<uint8_t>(value);
        break;
    case 0xa:
        conditionCodes = static_cast<uint8_t>(value);
        break;
    case 0xb:
        directPage = static_cast<uint8_t>(value);
        break;
    }
}

void Cpu6809::illegalOpcode(uint8_t opcode, uint16_t opcodeAddress)
{
    throw std::runtime_error(std::format("6809: illegal opcode or post byte {:02x} at {:04x}", opcode, opcodeAddress));
}

// returns 0 when no interrupt is taken
int Cpu6809::startInterrupt()
{
    if (firqLine && (conditionCodes & FLAG_FIRQ_MASK) == 0)
    {
        if (m_waitState != WaitState_Cwai)
        {
            conditionCodes &= ~FLAG_ENTIRE;
            push16(systemStack, programCounter);
            push8(systemStack, conditionCodes);
        }

        m_waitState = WaitState_None;
        conditionCodes |= FLAG_FIRQ_MASK | FLAG_IRQ_MASK;
        programCounter = read16(VECTOR_FIRQ);
        return CYCLES_FIRQ;
    }

    if (irqLine && (conditionCodes & FLAG_IRQ_MASK) == 0)
    {
        if (m_waitState != WaitState_Cwai)
        {
            conditionCodes |= FLAG_ENTIRE;
            pushEverything();
        }

        m_waitState = WaitState_None;
        conditionCodes |= FLAG_IRQ_MASK;
        programCounter = read16(VECTOR_IRQ);
        return CYCLES_IRQ;
    }

    // a masked interrupt still ends a sync
    if (m_waitState == WaitState_Sync && (irqLine || firqLine))
    {
        m_waitState = WaitState_None;
    }

    return 0;
}

int Cpu6809::step()
{
    int interruptCycles = startInterrupt();
    if (interruptCycles > 0)
    {
        return interruptCycles;
    }

    if (m_waitState != WaitState_None)
    {
        return CYCLES_WAITING;
    }

    uint8_t opcode = fetch8();

    if (opcode == 0x10)
    {
        return executePage2(fetch8());
    }

    if (opcode == 0x11)
    {
        return executePage3(fetch8());
    }

    return executePage1(opcode);
}

int Cpu6809::executePage1(uint8_t opcode)
{
    uint16_t opcodeAddress = static_cast<uint16_t>(programCounter - 1);
    int cycles = page1Cycles[opcode];

    if (cycles == ILLEGAL)
    {
        illegalOpcode(opcode, opcodeAddress);
    }

    if (opcode >= 0x80)
    {
        return cycles + executeAccumulatorOpcode(opcode);
    }

    uint8_t highNibble = opcode >> 4;
    uint8_t lowNibble = opcode & 0x0f;

    // memory read-modify-write and jmp: direct, indexed, extended
    if (highNibble == 0x0 || highNibble == 0x6 || highNibble == 0x7)
    {
        uint16_t address = 0;

        if (highNibble == 0x0)
        {
            address = directAddress();
        }
        else if (highNibble == 0x6)
        {
            address = indexedAddress(cycles);
        }
        else
        {
            address = extendedAddress();
        }

        if (lowNibble == 0xe) // jmp
        {
            programCounter = address;
        }
        else
        {
            uint8_t result = readModifyWrite(lowNibble, read8(address));

            if (lowNibble != 0xd) // tst doesn't write
            {
                write8(address, result);
            }
        }

        return cycles;
    }

    if (highNibble == 0x4)
    {
        accumulatorA = readModifyWrite(lowNibble, accumulatorA);
        return cycles;
    }

    if (highNibble == 0x5)
    {
        accumulatorB = readModifyWrite(lowNibble, accumulatorB);
        return cycles;
    }

    if (highNibble == 0x2)
    {
        int8_t offset = static_cast<int8_t>(fetch8());

        if (branchTaken(opcode))
        {
            programCounter = static_cast<uint16_t>(programCounter + offset);
        }

        return cycles;
    }

    switch (opcode)
    {
    case 0x12: // nop
        break;
    case 0x13: // sync
        m_waitState = WaitState_Sync;
        break;
    case 0x16: // lbra
    {
        uint16_t offset = fetch16();
        programCounter = static_cast<uint16_t>(programCounter + offset);
        break;
    }
    case 0x17: // lbsr
    {
        uint16_t offset = fetch16();
        push16(systemStack, programCounter);
        programCounter = static_cast<uint16_t>(programCounter + offset);
        break;
    }
    case 0x19: // daa
    {
        uint8_t correction = 0;
        uint8_t highDigit = accumulatorA & 0xf0;
        uint8_t lowDigit = accumulatorA & 0x0f;

        if (lowDigit > 0x09 || (conditionCodes & FLAG_HALF_CARRY))
        {
            correction |= 0x06;
        }
        if (highDigit > 0x80 && lowDigit > 0x09)
        {
            correction |= 0x60;
        }
        if (highDigit > 0x90 || (conditionCodes & FLAG_CARRY))
        {
            correction |= 0x60;
        }

        unsigned int result = accumulatorA + correction;
        accumulatorA = static_cast<uint8_t>(result);

        setNegativeAndZero8(accumulatorA);
        setFlag(FLAG_OVERFLOW, false);
        if (result & 0x100)
        {
            conditionCodes |= FLAG_CARRY; // keeps a carry already set
        }
        break;
    }
    case 0x1a: // orcc
        conditionCodes |= fetch8();
        break;
    case 0x1c: // andcc
        conditionCodes &= fetch8();
        break;
    case 0x1d: // sex
        accumulatorA = (accumulatorB & 0x80) ? 0xff : 0x00;
        setNegativeAndZero16(accumulatorD());
        setFlag(FLAG_OVERFLOW, false);
        break;
    case 0x1e: // exg
    {
        uint8_t registers = fetch8();
        uint8_t first = registers >> 4;
        uint8_t second = registers & 0x0f;
        uint16_t firstValue = readRegister(first);
        uint16_t secondValue = readRegister(second);
        writeRegister(first, secondValue);
        writeRegister(second, firstValue);
        break;
    }
    case 0x1f: // tfr
    {
        uint8_t registers = fetch8();
        writeRegister(registers & 0x0f, readRegister(registers >> 4));
        break;
    }
    case 0x30: // leax
        indexX = indexedAddress(cycles);
        setFlag(FLAG_ZERO, indexX == 0);
        break;
    case 0x31: // leay
        indexY = indexedAddress(cycles);
        setFlag(FLAG_ZERO, indexY == 0);
        break;
    case 0x32: // leas
        systemStack = indexedAddress(cycles);
        break;
    case 0x33: // leau
        userStack = indexedAddress(cycles);
        break;
    case 0x34: // pshs
        cycles += pushRegisters(systemStack, userStack, fetch8());
        break;
    case 0x35: // puls
        cycles += pullRegisters(systemStack, userStack, fetch8());
        break;
    case 0x36: // pshu
        cycles += pushRegisters(userStack, systemStack, fetch8());
        break;
    case 0x37: // pulu
        cycles += pullRegisters(userStack, systemStack, fetch8());
        break;
    case 0x39: // rts
        programCounter = pull16(systemStack);
        break;
    case 0x3a: // abx
        indexX = static_cast<uint16_t>(indexX + accumulatorB);
        break;
    case 0x3b: // rti
        conditionCodes = pull8(systemStack);
        if (conditionCodes & FLAG_ENTIRE)
        {
            cycles += pullRegisters(systemStack, userStack, 0xfe);
        }
        else
        {
            programCounter = pull16(systemStack);
        }
        break;
    case 0x3c: // cwai
        conditionCodes &= fetch8();
        conditionCodes |= FLAG_ENTIRE;
        pushEverything();
        m_waitState = WaitState_Cwai;
        break;
    case 0x3d: // mul
    {
        uint16_t result = static_cast<uint16_t>(accumulatorA * accumulatorB);
        setAccumulatorD(result);
        setFlag(FLAG_ZERO, result == 0);
        setFlag(FLAG_CARRY, (result & 0x80) != 0);
        break;
    }
    case 0x3f: // swi
        conditionCodes |= FLAG_ENTIRE;
        pushEverything();
        conditionCodes |= FLAG_IRQ_MASK | FLAG_FIRQ_MASK;
        programCounter = read16(VECTOR_SWI);
        break;
    default:
        illegalOpcode(opcode, opcodeAddress);
        break;
    }

    return cycles;
}

// opcodes 0x80 to 0xff: bit 6 picks a or b, bits 4 and 5 the addressing mode,
// the low nibble the operation. returns the indexed addressing cycles
int Cpu6809::executeAccumulatorOpcode(uint8_t opcode)
{
    int cycles = 0;
    bool usesB = (opcode & 0x40) != 0;
    int addressingMode = (opcode >> 4) & 0x03;
    uint8_t operation = opcode & 0x0f;
    uint8_t& accumulator = usesB ? accumulatorB : accumulatorA;

    // sta, stb
    if (operation == 0x7)
    {
        uint16_t address = operandAddress(addressingMode, cycles);
        write8(address, accumulator);
        setNegativeAndZero8(accumulator);
        setFlag(FLAG_OVERFLOW, false);
        return cycles;
    }

    // bsr, jsr
    if (operation == 0xd && !usesB)
    {
        if (addressingMode == ADDRESSING_IMMEDIATE)
        {
            int8_t offset = static_cast<int8_t>(fetch8());
            push16(systemStack, programCounter);
            programCounter = static_cast<uint16_t>(programCounter + offset);
        }
        else
        {
            uint16_t address = operandAddress(addressingMode, cycles);
            push16(systemStack, programCounter);
            programCounter = address;
        }
        return cycles;
    }

    // std, stx, stu
    if (operation == 0xd || operation == 0xf)
    {
        uint16_t address = operandAddress(addressingMode, cycles);
        uint16_t value = accumulatorD();

        if (operation == 0xf)
        {
            value = usesB ? userStack : indexX;
        }

        write16(address, value);
        setNegativeAndZero16(value);
        setFlag(FLAG_OVERFLOW, false);
        return cycles;
    }

    // subd, addd, cmpx, ldd, ldx, ldu
    if (operation == 0x3 || operation == 0xc || operation == 0xe)
    {
        uint16_t operand = 0;

        if (addressingMode == ADDRESSING_IMMEDIATE)
        {
            operand = fetch16();
        }
        else
        {
            operand = read16(operandAddress(addressingMode, cycles));
        }

        if (operation == 0x3)
        {
            if (usesB)
            {
                setAccumulatorD(add16(accumulatorD(), operand));
            }
            else
            {
                setAccumulatorD(subtract16(accumulatorD(), operand));
            }
        }
        else if (operation == 0xc && !usesB) // cmpx
        {
            subtract16(indexX, operand);
        }
        else
        {
            if (operation == 0xc)
            {
                setAccumulatorD(operand);
            }
            else if (usesB)
            {
                userStack = operand;
            }
            else
            {
                indexX = operand;
            }

            setNegativeAndZero16(operand);
            setFlag(FLAG_OVERFLOW, false);
        }

        return cycles;
    }

    // the 8 bit operations
    uint8_t operand = 0;

    if (addressingMode == ADDRESSING_IMMEDIATE)
    {
        operand = fetch8();
    }
    else
    {
        operand = read8(operandAddress(addressingMode, cycles));
    }

    uint8_t carry = conditionCodes & FLAG_CARRY;

    switch (operation)
    {
    case 0x0: // sub
        accumulator = subtract8(accumulator, operand, 0);
        break;
    case 0x1: // cmp
        subtract8(accumulator, operand, 0);
        break;
    case 0x2: // sbc
        accumulator = subtract8(accumulator, operand, carry);
        break;
    case 0x4: // and
        accumulator &= operand;
        setNegativeAndZero8(accumulator);
        setFlag(FLAG_OVERFLOW, false);
        break;
    case 0x5: // bit
        setNegativeAndZero8(accumulator & operand);
        setFlag(FLAG_OVERFLOW, false);
        break;
    case 0x6: // ld
        accumulator = operand;
        setNegativeAndZero8(accumulator);
        setFlag(FLAG_OVERFLOW, false);
        break;
    case 0x8: // eor
        accumulator ^= operand;
        setNegativeAndZero8(accumulator);
        setFlag(FLAG_OVERFLOW, false);
        break;
    case 0x9: // adc
        accumulator = add8(accumulator, operand, carry);
        break;
    case 0xa: // or
        accumulator |= operand;
        setNegativeAndZero8(accumulator);
        setFlag(FLAG_OVERFLOW, false);
        break;
    case 0xb: // add
        accumulator = add8(accumulator, operand, 0);
        break;
    }

    return cycles;
}

// 0x10 prefix: long branches, swi2, cmpd, cmpy, ldy, sty, lds, sts
int Cpu6809::executePage2(uint8_t opcode)
{
    uint16_t opcodeAddress = static_cast<uint16_t>(programCounter - 2);
    int cycles = 0;
    int addressingMode = (opcode >> 4) & 0x03;

    if (opcode >= 0x21 && opcode <= 0x2f)
    {
        uint16_t offset = fetch16();
        cycles = 5;

        if (branchTaken(opcode))
        {
            programCounter = static_cast<uint16_t>(programCounter + offset);
            cycles = 6;
        }

        return cycles;
    }

    if (opcode == 0x3f) // swi2
    {
        conditionCodes |= FLAG_ENTIRE;
        pushEverything();
        programCounter = read16(VECTOR_SWI2);
        return 20;
    }

    // immediate, direct, indexed, extended
    static const int compareCycles[4] = { 5, 7, 7, 8 };
    static const int loadStoreCycles[4] = { 4, 6, 6, 7 };

    switch (opcode)
    {
    case 0x83: // cmpd
    case 0x93:
    case 0xa3:
    case 0xb3:
    case 0x8c: // cmpy
    case 0x9c:
    case 0xac:
    case 0xbc:
    {
        cycles = compareCycles[addressingMode];
        uint16_t operand = 0;

        if (addressingMode == ADDRESSING_IMMEDIATE)
        {
            operand = fetch16();
        }
        else
        {
            operand = read16(operandAddress(addressingMode, cycles));
        }

        subtract16((opcode & 0x0f) == 0x3 ? accumulatorD() : indexY, operand);
        return cycles;
    }
    case 0x8e: // ldy
    case 0x9e:
    case 0xae:
    case 0xbe:
    case 0xce: // lds
    case 0xde:
    case 0xee:
    case 0xfe:
    {
        cycles = loadStoreCycles[addressingMode];
        uint16_t operand = 0;

        if (addressingMode == ADDRESSING_IMMEDIATE)
        {
            operand = fetch16();
        }
        else
        {
            operand = read16(operandAddress(addressingMode, cycles));
        }

        if (opcode & 0x40)
        {
            systemStack = operand;
        }
        else
        {
            indexY = operand;
        }

        setNegativeAndZero16(operand);
        setFlag(FLAG_OVERFLOW, false);
        return cycles;
    }
    case 0x9f: // sty
    case 0xaf:
    case 0xbf:
    case 0xdf: // sts
    case 0xef:
    case 0xff:
    {
        cycles = loadStoreCycles[addressingMode];
        uint16_t address = operandAddress(addressingMode, cycles);
        uint16_t value = (opcode & 0x40) ? systemStack : indexY;

        write16(address, value);
        setNegativeAndZero16(value);
        setFlag(FLAG_OVERFLOW, false);
        return cycles;
    }
    }

    illegalOpcode(opcode, opcodeAddress);
    return 0;
}

// 0x11 prefix: swi3, cmpu, cmps
int Cpu6809::executePage3(uint8_t opcode)
{
    uint16_t opcodeAddress = static_cast<uint16_t>(programCounter - 2);
    int addressingMode = (opcode >> 4) & 0x03;

    if (opcode == 0x3f) // swi3
    {
        conditionCodes |= FLAG_ENTIRE;
        pushEverything();
        programCounter = read16(VECTOR_SWI3);
        return 20;
    }

    static const int compareCycles[4] = { 5, 7, 7, 8 };

    switch (opcode)
    {
    case 0x83: // cmpu
    case 0x93:
    case 0xa3:
    case 0xb3:
    case 0x8c: // cmps
    case 0x9c:
    case 0xac:
    case 0xbc:
    {
        int cycles = compareCycles[addressingMode];
        uint16_t operand = 0;

        if (addressingMode == ADDRESSING_IMMEDIATE)
        {
            operand = fetch16();
        }
        else
        {
            operand = read16(operandAddress(addressingMode, cycles));
        }

        subtract16((opcode & 0x0f) == 0x3 ? userStack : systemStack, operand);
        return cycles;
    }
    }

    illegalOpcode(opcode, opcodeAddress);
    return 0;
}
