#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <cstdint>
#include <cstring> 
#include <cstdio>
#include <fstream>

// UART at 0x01030100 (RTL: apb_uart, 16550-style registers)
SC_MODULE(Uart) {
    tlm_utils::simple_target_socket<Uart> socket{"socket"};

    SC_CTOR(Uart) {
        socket.register_b_transport(this, &Uart::b_transport);
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t addr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();

        // 3 lowest bits (0-7)
        uint64_t idx = (addr / 4) & 0x7ULL;

        if (cmd == tlm::TLM_WRITE_COMMAND) {
            // write_reg(index, first byte of the payload)
            write_reg(idx, data[0]);
        } else if (cmd == tlm::TLM_READ_COMMAND) {
            // read: first byte = read_reg(index), other bytes = 0
            std::memset(data, 0, len);
            data[0] = read_reg(idx); 
        }

        trans.set_response_status(tlm::TLM_OK_RESPONSE);
        delay += sc_core::sc_time(10, sc_core::SC_NS);
    }

private:
    static constexpr uint8_t LCR_DLAB  = 0x80; // registers 0 and 1 are the divisor
    static constexpr uint8_t LSR_READY = 0x60; // transmitter empty

    uint8_t ier_ = 0;
    uint8_t lcr_ = 0;
    uint8_t mcr_ = 0;
    uint8_t scr_ = 0;
    uint8_t dll_ = 1; // divisor, low byte
    uint8_t dlm_ = 0; // divisor, high byte

    // binary: Windows must not change the newlines
    std::ofstream log_{"uart.log", std::ios::binary};

    void write_reg(uint64_t index, uint8_t value) {
        // TODO 5: switch on index; check DLAB for registers 0 and 1
    }

    uint8_t read_reg(uint64_t index) const {
        // TODO 6: switch on index; check DLAB for registers 0 and 1
        return 0;
    }

    void transmit(uint8_t character) {
        // TODO 7: print on screen and write to log_
    }
};
