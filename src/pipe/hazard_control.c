/**************************************************************************
 * C S 429 system emulator
 *
 * Bubble and stall checking logic.
 * STUDENT TO-DO:
 * Implement logic for hazard handling.
 *
 * handle_hazards is called from proc.c with the appropriate
 * parameters already set, you must implement the logic for it.
 *
 * You may optionally use the other three helper functions to
 * make it easier to follow your logic.
 **************************************************************************/

#include "hazard_control.h"
#include "hw_elts.h"
#include "machine.h"

extern machine_t guest;
extern mem_status_t dmem_status;
extern bool deassert_flags;

/* Use this method to actually bubble/stall a pipeline stage.
 * Call it in handle_hazards(). Do not modify this code. */
void pipe_control_stage(proc_stage_t stage, bool bubble, bool stall) {
    pipe_reg_t *pipe;
    switch (stage) {
        case S_FETCH:
            pipe = F_instr;
            break;
        case S_DECODE:
            pipe = D_instr;
            break;
        case S_EXECUTE:
            pipe = X_instr;
            break;
        case S_MEMORY:
            pipe = M_instr;
            break;
        case S_WBACK:
            pipe = W_instr;
            break;
        default:
            printf("Error: incorrect stage provided to pipe control.\n");
            return;
    }
    if (bubble && stall) {
        printf("Error: cannot bubble and stall at the same time.\n");
        pipe->ctl = P_ERROR;
    }
    // If we were previously in an error state, stay there.
    if (pipe->ctl == P_ERROR)
        return;

    if (bubble) {
        pipe->ctl = P_BUBBLE;
    } else if (stall) {
        pipe->ctl = P_STALL;
    } else {
        pipe->ctl = P_LOAD;
    }
}


bool check_ret_hazard(opcode_t D_opcode) {
    return D_opcode == OP_RET;
}

#ifdef EC
bool check_br_hazard(opcode_t D_opcode) {
    return D_opcode == OP_BR || D_opcode == OP_BLR;
}
#endif

bool check_mispred_branch_hazard(opcode_t X_opcode, bool X_condval) {
#ifdef EC
    if ((X_opcode == OP_CBZ || X_opcode == OP_CBNZ) && !X_condval) {
        return true;
    }
#endif
    return X_opcode == OP_B_COND && !X_condval;
}

bool check_load_use_hazard(opcode_t D_opcode, uint8_t D_src1, uint8_t D_src2,
                           opcode_t X_opcode, uint8_t X_dst) {
    if (X_opcode != OP_LDUR) return false;
    if (X_dst == XZR_NUM) return false;
    return X_dst == D_src1 || X_dst == D_src2;
}

bool error(stat_t status) {
    return status != STAT_AOK && status != STAT_BUB;
}

comb_logic_t handle_hazards(opcode_t D_opcode, uint8_t D_src1, uint8_t D_src2,
                            uint64_t D_val_a, opcode_t X_opcode, uint8_t X_dst,
                            bool X_condval) {
#ifdef PIPE
    (void) D_val_a;

    bool d_bad = error(D_out->status);
    bool x_bad = error(X_out->status);
    bool m_bad = error(M_out->status) || error(W_in->status);
    bool w_bad = error(W_out->status);

    deassert_flags = m_bad || w_bad;

    bool f_b = false, f_s = false;
    bool d_b = false, d_s = false;
    bool x_b = false, x_s = false;
    bool m_b = false, m_s = false;
    bool w_b = false, w_s = false;

    if (dmem_status == IN_FLIGHT) {
        f_s = d_s = x_s = m_s = true;
        w_b = true;
        pipe_control_stage(S_FETCH, f_b, f_s);
        pipe_control_stage(S_DECODE, d_b, d_s);
        pipe_control_stage(S_EXECUTE, x_b, x_s);
        pipe_control_stage(S_MEMORY, m_b, m_s);
        pipe_control_stage(S_WBACK, w_b, w_s);
        return;
    }

    if (w_bad) {
        f_s = d_s = x_s = m_s = w_s = true;
    } else if (m_bad) {
        f_s = d_s = x_s = m_s = true;
    } else if (x_bad) {
        f_s = d_s = true;
    } else if (d_bad) {
        f_s = true;
    } else {
        bool load_use = check_load_use_hazard(D_opcode, D_src1, D_src2,
                                              X_opcode, X_dst);
        bool mispred = check_mispred_branch_hazard(X_opcode, X_condval);
        bool ret_haz = check_ret_hazard(D_opcode);

#ifdef EC
        bool br_haz = check_br_hazard(D_opcode);
#endif

        if (load_use) {
            f_s = true;
            d_s = true;
            x_b = true;
        } else {
            if (mispred) {
                d_b = true;
                x_b = true;
            }
            if (ret_haz) {
                d_b = true;
            }
#ifdef EC
            if (br_haz) {
                d_b = true;
            }
#endif
        }
    }

    pipe_control_stage(S_FETCH, f_b, f_s);
    pipe_control_stage(S_DECODE, d_b, d_s);
    pipe_control_stage(S_EXECUTE, x_b, x_s);
    pipe_control_stage(S_MEMORY, m_b, m_s);
    pipe_control_stage(S_WBACK, w_b, w_s);
#else
    bool f_stall = F_out->status == STAT_HLT || F_out->status == STAT_INS;
    pipe_control_stage(S_FETCH, false, f_stall);
    pipe_control_stage(S_DECODE, false, false);
    pipe_control_stage(S_EXECUTE, false, false);
    pipe_control_stage(S_MEMORY, false, false);
    pipe_control_stage(S_WBACK, false, false);
#endif
}
