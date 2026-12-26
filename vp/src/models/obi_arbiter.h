#pragma once

#include <systemc>
#include <tlm>
#include <cstdint>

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
        CTRL, 
        PERIPH,
        DTU,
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
        // cycles a request waits while busy before gnt (DTU: 2) and how many it waited
        unsigned setup_cycles = 1;
        unsigned waited = 0;
    };

    struct ArbitrationResult {
        Master winner = Master::NONE;
        bool contention = false;
    };

    TargetState imem_state_;
    TargetState dmem_state_;
    TargetState ctrl_state_;
    TargetState periph_state_;
    TargetState dtu_state_;
    TargetState other_state_;

    // when the state changes, gnt must be updated even if req does not change
    sc_core::sc_event state_updated_event_{"state_updated_event"};

    SC_CTOR(ObiArbiter) {
        // PERIPH goes through an APB bridge (1 cycle latency)
        periph_state_.busy = true;
        // DTU window: its internal APB arbiter adds one more setup cycle
        dtu_state_.busy = true;
        dtu_state_.setup_cycles = 2;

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
    static Target decode_target(uint32_t addr) {
        if ((addr & 0xFFFF0000U) == 0x01000000U) {
            return Target::IMEM; 
        }
        if ((addr & 0xFFFF0000U) == 0x01010000U) {
            return Target::DMEM; 
        } 
        if ((addr & 0xFFFF0000U) == 0x01040000U) {
            return Target::CTRL; 
        } 
        if ((addr & 0xFFFFF000U) == 0x01052000U) {
            return Target::DTU;
        }
        if ((addr & 0xFFFF0000U) == 0x01030000U ||
            (addr & 0xFFFF0000U) == 0x01050000U) {
            return Target::PERIPH; 
        } 
        return Target::OTHER; 
    }

    TargetState& state_for(Target target) {
        switch (target) {
            case Target::IMEM:
                return imem_state_;
            case Target::DMEM:
                return dmem_state_;
            case Target::CTRL:
                return ctrl_state_;
            case Target::PERIPH:
                return periph_state_;
            case Target::DTU:
                return dtu_state_;
            case Target::OTHER:
            default:
                return other_state_;
        }
    }

    const TargetState& state_for(Target target) const {
        switch (target) {
            case Target::IMEM:
                return imem_state_;
            case Target::DMEM:
                return dmem_state_;
            case Target::CTRL:
                return ctrl_state_;
            case Target::PERIPH:
                return periph_state_;
            case Target::DTU:
                return dtu_state_;
            case Target::OTHER:
            default:
                return other_state_;
        }
    }

    // common function "who wins?" for a given target
    ArbitrationResult resolve_winner(Target target, 
                                     bool i_wants_target, 
                                     bool d_wants_target) const {
        const TargetState& st = state_for(target);
        ArbitrationResult res{};

        if (st.reserved != Master::NONE) {
            res.winner = st.reserved;
            res.contention = st.reserved_contention;
            return res;
        }

        if (i_wants_target && d_wants_target) {
            res.winner = st.priority; 
            res.contention = true;
        } else if (i_wants_target) {
            res.winner = Master::I;
            res.contention = false; 
        } else if (d_wants_target) {
            res.winner = Master::D;
            res.contention = false; 
        } else {
            res.winner = Master::NONE;
            res.contention = false; 
        } 

        return res;
    }

    void decide_gnt_method() {
        bool gnt_i = false; 
        bool gnt_d = false; 

        const bool i_active = i_req.read();
        const bool d_active = d_req.read();
        
        const Target i_target = i_active ? 
                                decode_target(i_addr.read()) :
                                Target::OTHER;
        const Target d_target = d_active ?
                                decode_target(d_addr.read()) : 
                                Target::OTHER;
        
        const Target targets[6] = {Target::IMEM, Target::DMEM, 
            Target::CTRL, Target::PERIPH, Target::DTU, Target::OTHER};
        for (Target t : targets) {
            const TargetState& st = state_for(t);

            // only OTHER has null pause up to now
            const bool is_blocked = (t != Target::OTHER) && st.busy;
            if (is_blocked) continue; 

            const bool i_wants = i_active && (i_target == t);
            const bool d_wants = d_active && (d_target == t);

            const ArbitrationResult arb = resolve_winner(t, i_wants, d_wants);

            // assign gnt only if the winner is asking now
            if (arb.winner == Master::I && i_wants) {
                gnt_i = true;
            } else if (arb.winner == Master::D && d_wants) {
                gnt_d = true;
            }
        }

        i_gnt.write(gnt_i);
        d_gnt.write(gnt_d);
    }

    void update_state_method() {
        const bool i_active = i_req.read();
        const bool d_active = d_req.read();
        
        const Target i_target = i_active ? 
                                decode_target(i_addr.read()) :
                                Target::OTHER;
        const Target d_target = d_active ?
                                decode_target(d_addr.read()) : 
                                Target::OTHER;
        
        const Target targets[6] = {Target::IMEM, Target::DMEM, 
            Target::CTRL, Target::PERIPH, Target::DTU, Target::OTHER};
        for (Target t : targets) {
            TargetState& st = state_for(t);

            const bool i_wants = i_active && (i_target == t);
            const bool d_wants = d_active && (d_target == t);

            const ArbitrationResult arb = resolve_winner(t, i_wants, d_wants);

            if (arb.winner == Master::NONE) {
                // no winner: free memory
                if (t == Target::PERIPH || t == Target::DTU) st.busy = true;
                else st.busy = false;
                st.waited = 0;

                st.reserved = Master::NONE; 
                st.reserved_contention = false; 
            } else if ((t != Target::OTHER) && st.busy) {
                // busy case
                st.reserved = arb.winner; 
                st.reserved_contention = arb.contention;
                if (++st.waited >= st.setup_cycles) {
                    st.busy = false;
                    st.waited = 0;
                }
            } else {
                // free case
                const bool winner_present = 
                    (arb.winner == Master::I && i_wants) ||
                    (arb.winner == Master::D && d_wants);

                if (winner_present) {
                    // the winner's request is accepted now
                    st.reserved = Master::NONE; 
                    st.reserved_contention = false; 

                    // round robin (rr_arb_tree.sv): after a contention the turn
                    // goes to the other master, otherwise to the winner itself
                    if (arb.contention) {
                        st.priority = (arb.winner == Master::I) ? 
                            Master::D : Master::I;
                    } else {
                        st.priority = arb.winner;
                    }

                    st.busy = (t != Target::OTHER);
                } else {
                    // reserved winner not present yet
                    st.busy = false; 
                }
            }
        }

        // force gnt's combinatorial update even if req doesn't change
        state_updated_event_.notify(sc_core::SC_ZERO_TIME);
    }
};
