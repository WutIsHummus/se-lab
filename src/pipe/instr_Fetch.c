/**************************************************************************
 * C S 429 system emulator
 *
 * instr_Fetch.c - Fetch stage of instruction processing pipeline.
 **************************************************************************/

#include "hw_elts.h"
#include "instr.h"
#include "instr_pipeline.h"
#include "machine.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

extern machine_t guest;
extern uint64_t F_PC;

/*
 * Select PC logic.
 * STUDENT TO-DO:
 * Write the next PC to *current_PC.
*/

static comb_logic_t
select_PC(uint64_t pred_PC,                  // The predicted PC
          opcode_t D_opcode, uint64_t val_a, // Possible correction from RET
          uint64_t D_seq_succ,               // this is only used in CBZ/CBNZ EC
          opcode_t M_opcode, bool M_cond_val, // b.cond correction
          uint64_t seq_succ,                  // Possible correction from B.cond
          uint64_t *current_PC) {
    
    if (M_opcode == OP_B_COND && !M_cond_val){
        *current_PC = seq_succ;
    }
#ifdef EC
    else if ((M_opcode == OP_CBZ || M_opcode == OP_CBNZ) && !M_cond_val){
        *current_PC = seq_succ;
    }
#endif
    else if (D_opcode == OP_RET){
        *current_PC = val_a;
    }
    #ifdef EC
    else if (D_opcode == OP_BR || D_opcode == OP_BLR){
        *current_PC = val_a;
    }
    #endif
    else {
        // base case gg go next
        *current_PC= pred_PC;
        
    }
    // Modify starting here.
    return;
}

/*
 * Predict PC logic. Conditional branches are predicted taken.
 * STUDENT TO-DO:
 * Write the predicted next PC to *predicted_PC
 * and the next sequential pc to *seq_succ.
 */
static comb_logic_t predict_PC(uint64_t current_PC, uint32_t insnbits,
                               opcode_t op, uint64_t *predicted_PC,
                               uint64_t *seq_succ) {
    /*
     * Students: Please leave this code
     * at the top of this function.
     * You may modify below it.
     */
    if (!current_PC) {
        return; // We use this to generate a halt instruction.
    }
    else if(op == OP_B || op == OP_BL){
        uint64_t offset = bitfield_s64(insnbits, 0, 26) << 2;
        *predicted_PC = current_PC + offset;
    }
    else if (op == OP_B_COND) {
        uint64_t offset = bitfield_s64(insnbits, 5, 19) << 2;
         *predicted_PC = current_PC + offset;
    }
    #ifdef EC
    else if (op == OP_CBNZ || op == OP_CBZ){
        uint64_t offset = bitfield_s64(insnbits, 5, 19) << 2;
         *predicted_PC = current_PC + offset;
    }
    #endif
    else {
        // based body works case
        *predicted_PC = current_PC + 4;
    }

    *seq_succ= current_PC + 4;
    
    // Modify starting here.
    return;
}

/*
 * Helper function to recognize the aliased instructions:
 * LSL (RI/RR), LSR (RI/RR), CMP, CMN, and TST. We do this only to simplify the
 * implementations of the shift operations (rather than having
 * to implement UBFM in full).
 * STUDENT TO-DO
 */
static void fix_instr_aliases(uint32_t insnbits, opcode_t *op) {
    switch (*op) {
        case OP_UBFM:{
            bool left = ((insnbits >> 10) & 0x3F) != 0x3F;
            *op = left ? OP_LSL_RI : OP_LSR_RI;
            break;
        } 
        case OP_UBFMV:{
            bool left = ((insnbits >> 10) & 0x1) != 0x1;
            *op = left ? OP_LSL_RR : OP_LSR_RR;
            break;
        }
        case OP_SUBS_RR:{
             bool cmp = ((insnbits & 0x1F) == 0x1F);
            if (cmp) {
                *op = OP_CMP_RR;
            }
            break;
        }
        case OP_ADDS_RR:{
            bool cmp = ((insnbits & 0x1F) == 0x1F);
            if (cmp) {
                *op = OP_CMN_RR;
            }
            break;
        }
        case OP_ANDS_RR:{
            bool cmp = ((insnbits & 0x1F) == 0x1F);
            if (cmp) {
                *op = OP_TST_RR;
            }
            break;
        }
#ifdef EC
        case OP_CSEL:{
            if ((insnbits >> 10) & 0x1) *op = OP_CSINC;
            break;
        }
        case OP_CSNEG:{
            if (!((insnbits >> 10) & 0x1)) *op = OP_CSINV;
            break;
        }
#endif
        default:
            return;
    }
    return;
}

/*
 * Fetch stage logic.
 * STUDENT TO-DO:
 * Implement the fetch stage.
 *
 * Use in as the input pipeline register,
 * and update the out pipeline register as output.
 * Additionally, update PC for the next
 * cycle's predicted PC.
 *
 * You will also need the following helper functions:
 * select_pc, predict_pc, and imem.
 */
comb_logic_t fetch_instr(f_instr_impl_t *in, d_instr_impl_t *out) {
    bool imem_err = 0;
    uint64_t current_PC = 0;

    // RET correction uses the value already read/forwarded into X stage.
    uint64_t val_a = X_out->val_a;

    #ifdef EC
    if (X_out->op  == OP_CBZ || X_out->op  == OP_CBNZ){
        val_a = X_out->val_a;
    }
    #endif

    select_PC(in->pred_PC, X_out->op, val_a,
        X_out->multipurpose_val.seq_succ_PC,
        M_out->op, M_out->cond_holds, M_out->multipurpose_val.seq_succ_PC, &current_PC);

    if (F_in->status == STAT_HLT) {
        out->insnbits = 0xD4400000U;
        out->op = OP_HLT;
        out->print_op = OP_HLT;
        out->format = ftable[out->op];
        out->multipurpose_val.seq_succ_PC = current_PC + 4;
        imem_err = false;
    } else if (current_PC == 0) {
        out->insnbits = 0xD4400000U;
        out->op = OP_HLT;
        out->print_op = OP_HLT;
        out->format = ftable[out->op];
        out->multipurpose_val.seq_succ_PC = current_PC + 4;
        imem_err = false;
    } else {
        imem(current_PC, &(out->insnbits), &imem_err);
        if (!imem_err){
            out->op = itable[(out->insnbits >> 21) & 0x7FF];
            fix_instr_aliases(out->insnbits, &(out->op));
            out->print_op = out->op;
            if (out->op != OP_ERROR){
                out->format = ftable[out->op];
                predict_PC(current_PC, out->insnbits, out->op, &F_PC , &(out->multipurpose_val.seq_succ_PC));
            } else {
              
                F_PC = current_PC + 4;
                out->multipurpose_val.seq_succ_PC = current_PC + 4;
            }
        } else {
            
            F_PC = current_PC + 4;
            out->multipurpose_val.seq_succ_PC = current_PC + 4;
            out->op = OP_ERROR;
            out->print_op = OP_ERROR;
            out->format = FORMAT_ERROR;
        }
    }

    if (imem_err || out->op == OP_ERROR) {
        in->status = STAT_INS;
        F_in->status = in->status;
    } else if (out->op == OP_HLT) {
        in->status = STAT_HLT;
        F_in->status = in->status;
    } else {
        in->status = STAT_AOK;
    }
    out->status = in->status;

    return;
}
