#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/multi_passthrough_target_socket.h>
#include <tlm_utils/multi_passthrough_initiator_socket.h>
#include <array>
#include <cstdint>
#include <cstddef>

#include "common/memmap.h"

SC_MODULE(Router) {
    // input: many initiators can connect here
    tlm_utils::multi_passthrough_target_socket<Router> target_socket{"RouterTarget"};

    // targets: the binding order in main gives the index used in routes, so
    // bind SRAM (0), EndOfTest (1), CtrlRegs (2), Uart (3), GPIO (4), Spi (5) in this order
    tlm_utils::multi_passthrough_initiator_socket<Router> initiator_socket{"RouterInitiator"};

    struct RouteEntry {
        uint64_t base;
        uint64_t size;
        int out_idx;
    };

    static constexpr size_t NUM_ROUTES = 6;
    std::array<RouteEntry, NUM_ROUTES> routes{{
        {memmap::SRAM_BASE, memmap::SRAM_SIZE, 0},
        {memmap::EOT_BASE, memmap::EOT_SIZE, 1}, 
        {memmap::CTRL_BASE, memmap::CTRL_SIZE, 2}, 
        {memmap::UART_BASE, memmap::UART_SIZE, 3}, 
        {memmap::GPIO_BASE, memmap::GPIO_SIZE, 4},
        {memmap::SPI_BASE, memmap::SPI_SIZE, 5}
    }};

    SC_CTOR(Router) {
        target_socket.register_b_transport(this, &Router::b_transport);
    }

    void b_transport(int id, tlm::tlm_generic_payload& trans, sc_core::sc_time& delay) {
        (void)id; // if unused

        uint64_t orig_addr = trans.get_address();
        uint64_t len = trans.get_data_length();

        // 1. search the correct line in the routing table
        const RouteEntry* matched = find_route(orig_addr, len);
        if (matched == nullptr) {
            trans.set_response_status(tlm::TLM_ADDRESS_ERROR_RESPONSE);
            return;
        }

        // 2. subtract the base 
        uint64_t local_addr = orig_addr - matched->base;
        trans.set_address(local_addr);

        // 3. send to the target
        initiator_socket[matched->out_idx]->b_transport(trans, delay);

        // 4. reset the original address on the payload
        trans.set_address(orig_addr);
    }

private:
    const RouteEntry* find_route(uint64_t addr, uint64_t len) const {
        for (const auto& r : routes) {
            // check on addr + len overflow
            if (addr >= r.base && (addr - r.base) <= r.size && len <= (r.size - (addr - r.base))) {
                return &r;
            }
        }
        return nullptr;
    }
};