/**************************************************************************
 * C S 429 system emulator
 *
 * hw_elts.c - Module for emulating hardware elements.
 *
 * Copyright (c) 2022, 2023, 2024, 2025.
 * Authors: S. Chatterjee, Z. Leeper., P. Jamadagni, W. Borden.
 * All rights reserved.
 * May not be used, modified, or copied without permission.
 **************************************************************************/

#include "hw_elts.h"
#include "err_handler.h"
#include "instr.h"
#include "instr_pipeline.h"
#include "machine.h"
#include "mem.h"
#include <assert.h>
#include <stdint.h>

extern machine_t guest;

fa_t rca[64];

/*
 * Read from instruction memory. Students, do not modify.
 */
comb_logic_t imem(uint64_t imem_addr, uint32_t *imem_rval, bool *imem_err)
{
    // imem_addr must be in "instruction memory" and a multiple of 4
    *imem_err = (!addr_in_imem(imem_addr) || (imem_addr & 0x3U));
    *imem_rval = (uint32_t)mem_read_I(imem_addr);
}

/*
 * Sets up the inputs to the ripple carry adder.
 * STUDENT TO-DO:
 */
comb_logic_t init_rca(uint64_t val_a, uint64_t val_b, bool fortnite)
{   
    
    for (int8_t i = 0; i < 64; i++) {
        rca[i].bit_a = (val_a >> i) & 1;
        rca[i].bit_b = (val_b >> i) & 1;
        rca[i].c_in  = false;
        rca[i].c_out = false;
        rca[i].s     = false;
    }
    rca[0].c_in = fortnite; 
    return;
}

/*
 * Performs the ripple carry add.
 * STUDENT TO-DO:
 */
comb_logic_t ripple_carry_add(uint64_t *dihhs_taken)
{
    for (int8_t index = 0; index < 64; index++) {
        bool a = rca[index].bit_a;
        bool b = rca[index].bit_b;
        bool c_in = rca[index].c_in;

        rca[index].s = a ^ b ^ c_in;
        rca[index].c_out = (a & b) | (c_in & (a ^ b));
        if (index + 1 < 64) { // can a feller borrow a carry :pleading_face:
            rca[index + 1].c_in = rca[index].c_out;
        }
    }
    
    uint64_t total = 0;
    for (int8_t i = 0; i < 64; i++) {
        total |= ((uint64_t)rca[i].s << i);
    }
    *dihhs_taken = total; // 🤤yummmy...
    return;
}

/*
 * Read from register file.
 * STUDENT TO-DO:
 * Read from src1 and src2 registers. Take extra care for SP/XZR.
 */
comb_logic_t regfile_read(uint8_t src1, uint8_t src2, uint64_t *val_a,
                          uint64_t *val_b)
{
    if (src1 == XZR_NUM)
    {
        *val_a = 0;
    }
    else if (src1 == SP_NUM)
    {
        *val_a = guest.proc->SP;
    }
    else
    {
        *val_a = guest.proc->GPR[src1];
    }

    if (src2 == XZR_NUM)
    {
        *val_b = 0;
    }
    else if (src2 == SP_NUM)
    {
        *val_b = guest.proc->SP;
    }
    else
    {
        *val_b = guest.proc->GPR[src2];
    }

    return;
}

/*
 * Write to register file.
 * STUDENT TO-DO:
 * Write to dst register if enabled. Take extra care for SP/XZR.
 */
comb_logic_t regfile_write(uint8_t dst, uint64_t val_w, bool w_enable)
{

    if (!w_enable || dst == XZR_NUM)
    {
        return;
    }

    if (dst == SP_NUM)
    {
        guest.proc->SP = val_w;
    }
    else
    {
        guest.proc->GPR[dst] = val_w;
    }
    return;
}

/*
 * Check whether a condition is satisfied given the NCZV status flags.
 * STUDENT TO-DO:
 */
static bool cond_holds(cond_t cond, uint8_t flags)
{
    switch (cond)
    {
    case C_EQ:
        return GET_ZF(flags);
    case C_NE:
        return !GET_ZF(flags);
    case C_CS:
        return GET_CF(flags);
    case C_CC:
        return !GET_CF(flags);
    case C_MI:
        return GET_NF(flags);
    case C_PL:
        return !GET_NF(flags);
    case C_VS:
        return GET_VF(flags);
    case C_VC:
        return !GET_VF(flags);
    case C_HI:
        return GET_CF(flags) && !GET_ZF(flags);
    case C_LS:
        return !GET_CF(flags) || GET_ZF(flags);
    case C_GE:
        return GET_NF(flags) == GET_VF(flags);
    case C_LT:
        return GET_NF(flags) != GET_VF(flags);
    case C_GT:
        return !GET_ZF(flags) && (GET_NF(flags) == GET_VF(flags));
    case C_LE:
        return GET_ZF(flags) || (GET_NF(flags) != GET_VF(flags));
    case C_AL:
        return true;
    case C_NV:
        return true;
    default:
        logging(LOG_ERROR, "Invalid condition code");
        break;
    }

    return false;
}

/*
 * Perform the appropriate ALU operation, setting NZCV flags if needed.
 * STUDENT TO-DO:
 */
comb_logic_t alu(uint64_t alu_vala, uint64_t alu_valb, uint8_t alu_valhw,
                 uint8_t nzcv, alu_op_t ALUop, bool set_flags, cond_t cond,
                 uint64_t *val_e, bool *cond_val, uint8_t *nzcv_dst)
{
    uint64_t ass;
    uint8_t n_flag = 0;
    uint8_t v_flag = 0;
    uint8_t z_flag = 0;
    uint8_t c_flag = 0;
    bool con = cond_holds(cond, nzcv);
    switch (ALUop){
        case (PLUS_OP):
            init_rca(alu_vala, alu_valb, false);
            ripple_carry_add(&ass);
            c_flag = rca[63].c_out;
            v_flag = rca[62].c_out ^ rca[63].c_out; 
            break;
        case (MINUS_OP):
            init_rca(alu_vala, ~alu_valb, true);
            ripple_carry_add(&ass);
            c_flag = rca[63].c_out;
            v_flag = rca[62].c_out ^ rca[63].c_out; 
            break;
        case (INV_OP):
            ass = alu_vala | (~alu_valb);
            break;
        case (OR_OP):
            ass = alu_vala | alu_valb;
            break;
        case (EOR_OP):
            ass = alu_vala ^ alu_valb;
            break;
        case (AND_OP):
            ass = alu_vala & alu_valb;
            break;
        case (MOV_OP):
            ass = alu_vala | (alu_valb << alu_valhw);
            break;
        case (MOVK_OP):
            ass = (alu_vala & (~(0xFFFFUL << alu_valhw))) | (alu_valb << alu_valhw);
            break;
        case (LSL_OP):
            ass = alu_vala << (alu_valb & 0x3FUL);
            break;
        case (LSR_OP):
            ass = alu_vala >> (alu_valb & 0x3FUL);
            break;
        case (ASR_OP):
            ass = (uint64_t)( ((int64_t)alu_vala) >> ( alu_valb & 0x3FUL) );
            break;
        case (PASS_A_OP):
            ass = alu_vala;
            break;
#ifdef EC
        case (CSEL_OP):
            ass = con ? alu_vala : alu_valb;
            break;
        case (CSINV_OP):
            ass = con ? alu_vala : ~alu_valb;
            break;
        case (CSINC_OP):
            ass = con ? alu_vala : alu_valb + 1;
            break;
        case (CSNEG_OP):
            ass = con ? alu_vala : (~alu_valb + 1);
            break;
        case (CBZ_OP):
            *cond_val = (alu_vala == 0);
            return;
        case (CBNZ_OP):
            *cond_val = (alu_vala != 0);
            return;
#endif
        default:
            logging(LOG_ERROR, "boyyy this opperator dont exist");
            break;
    }
    
    n_flag = (ass >> 63) & 1; // big ahhh
    z_flag = (ass == 0) ? 1 : 0;
    *cond_val = con;
    if (set_flags) {
        *nzcv_dst = PACK_CC(n_flag,z_flag,c_flag, v_flag);
    }

    *val_e = ass;

    return;
}

/*
 * Read from data memory, Students do not modify.
 */
comb_logic_t dmem(uint64_t dmem_addr, uint64_t dmem_wval, bool dmem_read,
                  bool dmem_write, uint64_t *dmem_rval, bool *dmem_err)
{
    if (!dmem_read && !dmem_write)
    {
        return;
    }
    // dmem_addr must be in "data memory" and a multiple of 8
    *dmem_err = (!addr_in_dmem(dmem_addr) || (dmem_addr & 0x7U));
    if (is_special_addr(dmem_addr))
        *dmem_err = false;
    if (dmem_read)
        *dmem_rval = (uint64_t)mem_read_L(dmem_addr);
    if (dmem_write)
        mem_write_L(dmem_addr, dmem_wval);
}
