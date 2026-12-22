#ifndef CPU6809_INCLUDE_H
#define CPU6809_INCLUDE_H

#include <cstdint>

// a Motorola 6809, one instruction at a time, counting each instruction's cycles
class Cpu6809
{
public:
    // the machine around the cpu
    class Bus
    {
    public:
        virtual ~Bus() = default;
        virtual uint8_t read(uint16_t address) = 0;
        virtual void write(uint16_t address, uint8_t value) = 0;
    };

    explicit Cpu6809(Bus& bus);

    void reset();

    // runs one instruction, or starts a pending interrupt. returns the cycles it took
    int step();

    // the interrupt lines. the machine holds them until the cause is cleared
    bool irqLine = false;
    bool firqLine = false;

    uint8_t accumulatorA = 0;
    uint8_t accumulatorB = 0;
    uint16_t indexX = 0;
    uint16_t indexY = 0;
    uint16_t userStack = 0;
    uint16_t systemStack = 0;
    uint16_t programCounter = 0;
    uint8_t directPage = 0;
    uint8_t conditionCodes = 0;

private:
    enum WaitState
    {
        WaitState_None,
        WaitState_Cwai, // registers already pushed
        WaitState_Sync
    };

    Bus& m_bus;
    WaitState m_waitState = WaitState_None;

    uint16_t accumulatorD() const;
    void setAccumulatorD(uint16_t value);

    uint8_t read8(uint16_t address);
    uint16_t read16(uint16_t address);
    void write8(uint16_t address, uint8_t value);
    void write16(uint16_t address, uint16_t value);
    uint8_t fetch8();
    uint16_t fetch16();

    void push8(uint16_t& stackPointer, uint8_t value);
    void push16(uint16_t& stackPointer, uint16_t value);
    uint8_t pull8(uint16_t& stackPointer);
    uint16_t pull16(uint16_t& stackPointer);
    void pushEverything();
    int pushRegisters(uint16_t& stackPointer, uint16_t& otherStackPointer, uint8_t registerMask);
    int pullRegisters(uint16_t& stackPointer, uint16_t& otherStackPointer, uint8_t registerMask);

    uint16_t directAddress();
    uint16_t extendedAddress();
    uint16_t indexedAddress(int& cycles);
    uint16_t& indexRegister(uint8_t postByte);
    uint16_t operandAddress(int addressingMode, int& cycles);

    void setNegativeAndZero8(uint8_t value);
    void setNegativeAndZero16(uint16_t value);
    void setFlag(uint8_t flag, bool isSet);
    uint8_t add8(uint8_t left, uint8_t right, uint8_t carryIn);
    uint8_t subtract8(uint8_t left, uint8_t right, uint8_t carryIn);
    uint16_t add16(uint16_t left, uint16_t right);
    uint16_t subtract16(uint16_t left, uint16_t right);
    uint8_t readModifyWrite(uint8_t operation, uint8_t value);
    bool branchTaken(uint8_t opcode) const;

    uint16_t readRegister(uint8_t registerCode) const;
    void writeRegister(uint8_t registerCode, uint16_t value);

    int startInterrupt();
    int executePage1(uint8_t opcode);
    int executePage2(uint8_t opcode);
    int executePage3(uint8_t opcode);
    int executeAccumulatorOpcode(uint8_t opcode);
    void illegalOpcode(uint8_t opcode, uint16_t opcodeAddress);
};

#endif
