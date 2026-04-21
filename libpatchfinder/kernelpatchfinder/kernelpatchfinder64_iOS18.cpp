//
//  kernelpatchfinder64_iOS18.cpp
//  libpatchfinder
//
//  Created by tihmstar on 08.06.22.
//

#include "kernelpatchfinder64_iOS18.hpp"
#include "../../include/libpatchfinder/OFexception.hpp"
#include <libgeneral/macros.h>
#include "../all64.h"
#include "sbops64.h"
#include <string.h>

using namespace tihmstar;
using namespace patchfinder;
using namespace libinsn;
using namespace arm64;

patchfinder64::loc_t kernelpatchfinder64_iOS18::find_vm_pages(){
    UNCACHELOC;
    loc_t str = findstr("vm pages array", true);
    debug("str=0x%016llx",str);
    
    loc_t ref = find_literal_ref(str);
    debug("ref=0x%016llx",ref);
    
    vmem iter = _vmem->getIter(ref);
    while ((++iter).supertype() != insn::sut_branch_imm)
        ;
    
    loc_t block = find_register_value(iter, 4);
    debug("block=0x%016llx",block);
    
    loc_t bfunc = (deref(block +0x10) & 0xffffffff) + find_base();
    debug("bfunc=0x%016llx",bfunc);
    
    iter = bfunc;
    
    while ((++iter).supertype() != insn::sut_branch_imm || iter() == insn::bl)
        ;
    
    while (--iter != insn::ldr)
        ;
    uint64_t res = find_register_value(iter.pc()+4, iter().rt());
    
    RETCACHELOC(res);
}

patchfinder64::loc_t kernelpatchfinder64_iOS18::find_vm_page_array_beginning_addr(){
    UNCACHELOC;
    /*
     * iOS 18 changed the code pattern around "page_frame_init".
     * The string now lives inside _pmap_steal_memory_internal (used as a
     * strncpy source for a trace/log event).  After the string ref there are
     * multiple BL instructions before the one that allocates the vm_pages
     * array.  The allocating BL is uniquely identified by the instruction
     * sequence that follows it:
     *
     *   BL  _pmap_steal_memory_internal   ; allocate vm_pages array
     *   ADRP Xn, _vm_pages@PAGE           ; ← beginning_addr store
     *   STR  X0, [Xn, _vm_pages@PAGEOFF]
     *   ADD  Xm, Xsize, X0               ; compute end = start + size
     *   ADRP Xp, _vm_pages_end@PAGE      ; ← ending_addr store (next fn)
     *   ...
     *
     * The preceding BL+ADRP+STR pairs store unrelated globals and are
     * followed by MOV/LDR rather than ADD, so the ADD acts as a
     * discriminator.
     */
    loc_t str = findstr("page_frame_init", true);
    debug("str=0x%016llx", str);

    loc_t ref = find_literal_ref(str);
    debug("ref=0x%016llx", ref);

    vmem iter = _vmem->getIter(ref);

    loc_t dst = 0;
    while (true) {
        // advance to next BL (throw if we hit RET without finding the pattern)
        while (++iter != insn::bl)
            assure(iter() != insn::ret);

        vmem t = iter;

        // Must be followed by ADRP Xn
        if (++t != insn::adrp) continue;
        int rn = t().rd();
        dst = t().imm();

        // Then STR X?, [Xn, #off]
        if (++t != insn::str || t().rn() != rn) continue;
        dst += t().imm();

        // Then ADD (computes end-of-array = start + size)
        if (++t != insn::add) continue;

        // Then ADRP for vm_pages_end — confirms this is the right BL
        if (++t != insn::adrp) continue;

        // Pattern matched: dst = address of _vm_pages = vm_page_array_beginning_addr
        break;
    }

    RETCACHELOC(dst);
}

patchfinder64::loc_t kernelpatchfinder64_iOS18::find_vm_page_array_ending_addr(){
    UNCACHELOC;
    /*
     * Same anchor as find_vm_page_array_beginning_addr().
     * After the matching BL the sequence is:
     *
     *   BL   _pmap_steal_memory_internal
     *   ADRP Xn, _vm_pages@PAGE
     *   STR  X0, [Xn, _vm_pages@PAGEOFF]
     *   ADD  Xm, Xsize, X0
     *   ADRP Xp, _vm_pages_end@PAGE      ← ending_addr
     *   STR  Xm, [Xp, _vm_pages_end@PAGEOFF]
     */
    loc_t str = findstr("page_frame_init", true);
    debug("str=0x%016llx", str);

    loc_t ref = find_literal_ref(str);
    debug("ref=0x%016llx", ref);

    vmem iter = _vmem->getIter(ref);

    loc_t dst = 0;
    while (true) {
        while (++iter != insn::bl)
            assure(iter() != insn::ret);

        vmem t = iter;

        // ADRP Xn  (beginning store)
        if (++t != insn::adrp) continue;
        int rn = t().rd();

        // STR X0, [Xn, #off]
        if (++t != insn::str || t().rn() != rn) continue;

        // ADD  (compute end address)
        if (++t != insn::add) continue;

        // ADRP Xp  (ending store)
        if (++t != insn::adrp) continue;
        int rp = t().rd();
        dst = t().imm();

        // STR Xm, [Xp, #off]
        if (++t != insn::str || t().rn() != rp) continue;
        dst += t().imm();

        // Pattern matched: dst = address of _vm_pages_end = vm_page_array_ending_addr
        break;
    }

    RETCACHELOC(dst);
}

patchfinder64::loc_t kernelpatchfinder64_iOS18::find_vm_first_phys_ppnum(){
    UNCACHELOC;
    /*
     * iOS 18 renamed vm_first_phys_ppnum → vm_pages_first_pnum.
     * It appears in vm_page_for_ppnum_panic():
     *
     *   void vm_page_for_ppnum_panic(ppnum_t pnum) {
     *       if (pnum < pmap_first_pnum)
     *           panic("physical page is before the start of DRAM...");
     *       panic("physical page is beyond the end of managed DRAM: %#x >= %#x)",
     *             pnum, vm_pages_first_pnum + vm_pages_count);
     *   }
     *
     * Compiled layout of the function:
     *   ADRP Xn, pmap_first_pnum@PAGE
     *   LDR  Wn, [Xn, pmap_first_pnum@PAGEOFF]
     *   CMP  Wn, W0  (pnum)
     *   B.LS → "beyond" block             ← first bcond in function
     *   [... "before" panic ...]
     *
     *  "beyond" block:
     *   ADRP Xm, vm_pages_first_pnum@PAGE  ← dst
     *   LDR  Wm, [Xm, #off]                ← dst += off
     *   ADRP Xk, vm_pages_count@PAGE
     *   LDR  Wk, [Xk, #off]
     *   ADD  Wm, Wm, Wk
     *   ...  panic("physical page is beyond...")
     */
    loc_t str = findstr("physical page is before", false);
    debug("str=0x%016llx", str);

    loc_t ref = find_literal_ref(str);
    debug("ref=0x%016llx", ref);

    loc_t bof = find_bof(ref);
    debug("bof=0x%016llx", bof);

    vmem iter = _vmem->getIter(bof);

    // First conditional branch branches to the "beyond end" block
    // when pnum >= pmap_first_pnum (i.e. NOT "before start")
    while (++iter != insn::bcond)
        assure(iter() != insn::ret);

    // Jump to branch target → start of "beyond end" block
    iter = iter().imm();

    // First ADRP + LDR in that block loads vm_pages_first_pnum
    loc_t dst = 0;
    while (++iter != insn::adrp)
        assure(iter() != insn::ret);
    dst = iter().imm();

    assure(++iter == insn::ldr);
    dst += iter().imm();

    RETCACHELOC(dst);
}
