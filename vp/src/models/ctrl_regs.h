#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

// controller registers at 0x01040000 (src/rtl/SS_Ctrl_reg_array.sv)
SC_MODULE(CtrlRegs) {
    tlm_utils::simple_target_socket<CtrlRegs> socket{"socket"};

    SC_CTOR(CtrlRegs) {
        socket.register_b_transport(this, &CtrlRegs::b_transport);
        regs_[0x000 / 4] = 0x5;
        regs_[0x024 / 4] = 0x4;

        // from 0x28 to 0x94
        for (size_t i = 0; i < 28; ++i) {
            regs_[(0x028 / 4) + i] = 0xD;
        }
        
        regs_[0x100 / 4] = 0x6F;
        regs_[0x104 / 4] = 0x6F;
        regs_[0x180 / 4] = 0x6F;
        regs_[0x184 / 4] = 0x6F;
    }

    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t addr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();

        uint64_t idx = addr / 4;

        // register does not exist: warning, reads return 0
        if (!exists(idx)) {
            std::printf("[Ctrl Regs] Warning: offset=0x%llx does not exist\n",
                        static_cast<unsigned long long>(addr));
            if (cmd == tlm::TLM_READ_COMMAND) {
                std::memset(data, 0, len);
            }
            trans.set_response_status(tlm::TLM_OK_RESPONSE);
            delay += sc_core::sc_time(10, sc_core::SC_NS);
            return; 
        }

        // read: regs_ to payload, write: payload to regs_
        if (cmd == tlm::TLM_READ_COMMAND) {
            std::memcpy(data, &regs_[idx], len);
        } else if (cmd == tlm::TLM_WRITE_COMMAND) {
            std::memcpy(&regs_[idx], data, len);
        }
        
        trans.set_response_status(tlm::TLM_OK_RESPONSE);
        delay += sc_core::sc_time(10, sc_core::SC_NS);
    }

    // read a register without a bus transaction 
    uint32_t peek(uint64_t offset) const {
        return regs_[offset / 4];
    }

private:
    // one slot per 32-bit word, from 0x000 to 0x184
    static constexpr size_t NUM_REGS = 0x188 / 4;
    std::array<uint32_t, NUM_REGS> regs_{};

    static bool exists(uint64_t index) {
        // offsets: 0x00-0x94, 0x100, 0x104, 0x180, 0x184
        return (index <= 0x94 / 4 || 
                index == 0x100 / 4 ||
                index == 0x104 / 4 ||
                index == 0x180 / 4 ||
                index == 0x184 / 4);
    }
};
