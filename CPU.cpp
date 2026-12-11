//
// Created by VVV_V on 16.10.2026.
//

#include "CPU.h"
#include <limits>
#include <stdexcept>

CPU::CPU()
    : PC(0),
      IR(0),
      FLAGS(0),
      halted(false)
{
    reset();
}

void CPU::reset() {
    PC = 0x0000;
    IR = 0;
    FLAGS = 0;

    stack.clear();

    halted = false;
}



void CPU::step() {
    if (halted) {
        return;
    }

    // FETCH
    IR = memory.read(PC);
    ++PC;

    // DECODE: PUSH/LIT
    if (IR & 0x8000) {
        uint16_t value = IR & 0x7FFF;
        stack.push(value);
        return;
    }

    // EXECUTE: остальные команды
    switch (IR) {

        case 0x0001:   // ADD
        case 0x000D: { // ADC
            const bool withCarry = IR == 0x000D;
            if (stack.size() < 2) {
                throw std::underflow_error(
                    withCarry ? "ADC requires two operands" : "ADD requires two operands"
                );
            }

            uint16_t b = stack.pop();
            uint16_t a = stack.pop();

            const unsigned carryIn = withCarry && (FLAGS & FLAG_CF);
            uint32_t fullResult = static_cast<uint32_t>(a) + b + carryIn;

            uint16_t result =
                static_cast<uint16_t>(fullResult);

            FLAGS = 0;

            if (result == 0) {
                FLAGS |= FLAG_ZF;
            }
            if (fullResult > 0xFFFF) {
                FLAGS |= FLAG_CF;
            }
            if (result & 0x8000) {
                FLAGS |= FLAG_SF;
            }
            stack.push(result);
            break;
        }


        case 0x0002: { // SUB
            if (stack.size() < 2) {
                throw std::underflow_error(
                    "SUB requires two operands"
                );
            }

            uint16_t b = stack.pop();
            uint16_t a = stack.pop();

            uint16_t result =
                static_cast<uint16_t>(a - b);

            FLAGS = 0;

            if (result == 0) {
                FLAGS |= FLAG_ZF;
            }
            if (a < b) {
                FLAGS |= FLAG_CF;
            }
            if (result & 0x8000) {
                FLAGS |= FLAG_SF;
            }
            stack.push(result);
            break;
        }


        case 0x0003: { // DUP
            uint16_t value = stack.peek();
            stack.push(value);
            break;
        }

        case 0x0004: { // DROP
            stack.pop();
            break;
        }

        case 0x0005: { // SWAP
            if (stack.size() < 2) {
                throw std::underflow_error(
                    "SWAP requires two operands"
                );
            }

            uint16_t a = stack.pop();
            uint16_t b = stack.pop();

            stack.push(a);
            stack.push(b);
            break;
        }

        case 0x0006: { // READ
            uint16_t address = stack.pop();

            uint16_t value = memory.read(address);

            stack.push(value);
            break;
        }

        case 0x0007: { // WRITE
            if (stack.size() < 2) {
                throw std::underflow_error(
                    "WRITE requires two operands"
                );
            }

            uint16_t address = stack.pop();
            uint16_t value = stack.pop();

            memory.write(address, value);
            break;
        }


        case 0x0008: { // JMP
            uint16_t address = stack.pop();

            PC = address;
            break;
        }

        case 0x0009: { // JNZ
            if (stack.size() < 2) {
                throw std::underflow_error(
                    "JNZ requires two operands"
                );
            }

            uint16_t address = stack.pop();
            uint16_t condition = stack.pop();

            if (condition != 0) {
                PC = address;
            }

            break;
        }

        case 0x000A: { // HALT
            halted = true;
            break;
        }

        case 0x000B: { // MUL
            if (stack.size() < 2) {
                throw std::underflow_error("MUL requires two operands");
            }

            const int32_t b = static_cast<int16_t>(stack.pop());
            const int32_t a = static_cast<int16_t>(stack.pop());
            const int32_t product = a * b;
            const uint16_t low = static_cast<uint16_t>(product);
            const uint16_t high = static_cast<uint16_t>(static_cast<uint32_t>(product) >> 16);

            FLAGS = 0;
            if (product == 0) {
                FLAGS |= FLAG_ZF;
            }
            if (product < 0) {
                FLAGS |= FLAG_SF;
            }
            if (product < std::numeric_limits<int16_t>::min() ||
                product > std::numeric_limits<int16_t>::max()) {
                FLAGS |= FLAG_CF;
            }
            stack.push(high);
            stack.push(low);
            break;
        }

        case 0x000E: { // SXT: extend the sign by one word, preserving CF for ADC
            const uint16_t word = stack.peek();
            stack.push((word & 0x8000) ? 0xFFFF : 0);
            break;
        }


        default:
            throw std::runtime_error(
                "Unknown instruction"
            );
    }
}



void CPU::loadWord(uint16_t address, uint16_t value) {
    memory.write(address, value);
}

uint16_t CPU::getPC() const {
    return PC;
}

std::size_t CPU::getSP() const {
    return stack.size();
}

uint16_t CPU::getTop() const {
    return stack.peek();
}

uint16_t CPU::readWord(uint16_t address) const {
    return memory.read(address);
}

bool CPU::isHalted() const {
    return halted;
}

uint16_t CPU::getFLAGS() const {
    return FLAGS;
}


std::size_t CPU::run(std::size_t maxSteps) {
    std::size_t steps = 0;

    while (!halted && steps < maxSteps) {
        step();
        ++steps;
    }

    return steps;
}

uint16_t CPU::getIR() const {
    return IR;
}

uint16_t CPU::getStackAt(std::size_t index) const {
    return stack.getAt(index);
}
