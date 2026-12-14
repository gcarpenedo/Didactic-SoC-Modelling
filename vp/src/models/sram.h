#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_target_socket.h>
#include <vector>
#include <cstring>
#include <cstdint>

SC_MODULE(Sram) {
    tlm_utils::simple_target_socket<Sram> socket{"SRAM"};

    static constexpr size_t MEM_SIZE = 128 * 1024;
    std::vector<uint8_t> mem;

    SC_CTOR(Sram) : mem(MEM_SIZE, 0) {
        socket.register_b_transport(this, &Sram::b_transport);
    }
 
    void b_transport(tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        tlm::tlm_command cmd = trans.get_command();
        uint64_t adr = trans.get_address();
        unsigned char* data = trans.get_data_ptr();
        unsigned int len = trans.get_data_length();
        unsigned char* byte_enable = trans.get_byte_enable_ptr();
        unsigned int be_len = trans.get_byte_enable_length();

        // invalid address 
        if (data == nullptr || adr > MEM_SIZE || len > MEM_SIZE - adr) {
            trans.set_response_status(tlm::TLM_ADDRESS_ERROR_RESPONSE);
            return;
        }

        if (cmd == tlm::TLM_READ_COMMAND) {
            std::memcpy(data, &mem[adr], len);
        } else if (cmd == tlm::TLM_WRITE_COMMAND) {
            for (unsigned int i = 0; i < len; i++) {
                bool enabled = true; 
                if (byte_enable != nullptr && be_len > 0) {
                    enabled = (byte_enable[i % be_len] == 0xFF);
                }
                if (enabled) mem[adr + i] = data[i];
            }
        }
        
        trans.set_response_status(tlm::TLM_OK_RESPONSE);
        
        delay += sc_core::sc_time(10, sc_core::SC_NS); // 1 cycle latency
    }

    // direct access (backdoor): it writes a 32-bit little-endian word without using TLM
    void write_word_backdoor(uint64_t adr, uint32_t word) {
        if (adr > MEM_SIZE || sizeof(uint32_t) > MEM_SIZE - adr) {
            SC_REPORT_ERROR("SRAM", "Backdoor write out of bounds");
            return;
        }

        mem[adr + 0] = static_cast<uint8_t>(word & 0xFFu);
        mem[adr + 1] = static_cast<uint8_t>((word >> 8) & 0xFFu);
        mem[adr + 2] = static_cast<uint8_t>((word >> 16) & 0xFFu);
        mem[adr + 3] = static_cast<uint8_t>((word >> 24) & 0xFFu);
    }

    // direct access (backdoor): it reads a 32-bit little-endian word without using TLM
    uint32_t read_word_backdoor(uint64_t adr) const {
        if (adr > MEM_SIZE || sizeof(uint32_t) > MEM_SIZE - adr) {
            SC_REPORT_ERROR("SRAM", "Backdoor read out of bounds");
            return 0;
        }

        return static_cast<uint32_t>(mem[adr + 0])
             | (static_cast<uint32_t>(mem[adr + 1]) << 8)
             | (static_cast<uint32_t>(mem[adr + 2]) << 16)
             | (static_cast<uint32_t>(mem[adr + 3]) << 24);
    }
};