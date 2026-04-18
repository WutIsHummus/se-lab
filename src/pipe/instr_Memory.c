/**************************************************************************
 * C S 429 system emulator
 *
 * instr_Memory.c - Memory stage of instruction processing pipeline.
 **************************************************************************/

#include "hw_elts.h"
#include "instr.h"
#include "instr_pipeline.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

extern uint64_t M_PC;

extern comb_logic_t copy_w_ctl_sigs(w_ctl_sigs_t *, w_ctl_sigs_t *);

/*
 * Memory stage logic.
 * STUDENT TO-DO:
 * Implement the memory stage.
 *
 * Use in as the input pipeline register,
 * and update the out pipeline register as output.
 *
 * You will need the following helper functions:
 * copy_w_ctl_signals and dmem.
 */
comb_logic_t memory_instr(m_instr_impl_t *in, w_instr_impl_t *out) {
    bool m_err = false;
    dmem(in->val_ex, in->val_b, in->M_sigs.dmem_read, in->M_sigs.dmem_write, &out->val_mem, &m_err);
    out->val_ex = in->val_ex;
    out->print_op = in->print_op;
    out->dst = in->dst;
    out->op = in->op;
    copy_w_ctl_sigs(&out->W_sigs, &in->W_sigs);
    if (m_err) {
        out->status = STAT_ADR;
    }
    else {
        out->status = in->status;
    }

    M_PC = in->multipurpose_val.seq_succ_PC - 4;
    return;
}
