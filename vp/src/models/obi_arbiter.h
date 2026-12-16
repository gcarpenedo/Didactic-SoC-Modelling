#pragma once

#include <systemc>
#include <tlm>
#include <tlm_utils/simple_initiator_socket.h>
#include <deque>
#include <array>
#include <cstdint>
#include <cstdio>

SC_MODULE(ObiArbiter) {
    sc_core::sc_in<bool> clk{"clk"};
    sc_core::sc_in<bool> i_req{"i_req"};
    sc_core::sc_in<uint32_t> i_addr{"i_addr"};
    sc_core::sc_in<bool> d_req{"d_req"};
    sc_core::sc_in<uint32_t> d_addr{"d_addr"};

    sc_core::sc_out<bool> i_gnt{"i_gnt"};
    sc_core::sc_out<bool> d_gnt{"d_gnt"};

    enum class Target {
        IMEM, 
        DMEM, 
        OTHER
    };

    enum class Master {
        NONE, 
        I,
        D
    };

    struct TargetState {
        bool busy = false; 
        Master priority = Master::I;
        Master reserved = Master::NONE;
        bool reserved_contention = false;
    };

    struct ArbitrationResult {
        Master winner = Master::NONE;
        bool contention = false;
    };

    TargetState imem_state_;
    TargetState dmem_state_;
    TargetState other_state_;

    // when the state changes, gnt must be updated even if req does not change
    sc_core::sc_event state_updated_event_{"state_updated_event"};

    SC_CTOR(ObiArbiter) {
        // decide gnt 
        SC_METHOD(decide_gnt_method);
        sensitive << i_req << i_addr 
                  << d_req << d_addr 
                  << state_updated_event_;

        // update state (sensitive to clk posedge)
        SC_METHOD(update_state_method);
        sensitive << clk.pos();
        dont_initialize();
    }

private:
    void decide_gnt_method() {
        // implementation for deciding gnt
    }

    void update_state_method() {
        // implementation for updating state
    }
};
