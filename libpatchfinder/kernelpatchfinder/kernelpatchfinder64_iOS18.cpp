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
