//
//  kernelpatchfinder64_iOS18.hpp
//  libpatchfinder
//
//  Created by tihmstar on 08.06.22.
//

#ifndef kernelpatchfinder64_iOS18_hpp
#define kernelpatchfinder64_iOS18_hpp

#include "kernelpatchfinder64_iOS17.hpp"

namespace tihmstar {
namespace patchfinder {
    class kernelpatchfinder64_iOS18 : public kernelpatchfinder64_iOS17{
    public:
        using kernelpatchfinder64_iOS17::kernelpatchfinder64_iOS17;
        virtual loc_t find_vm_pages() override;
        virtual loc_t find_vm_page_array_beginning_addr() override;
        virtual loc_t find_vm_page_array_ending_addr() override;
        virtual loc_t find_vm_first_phys_ppnum() override;
    };
}
}
#endif /* kernelpatchfinder64_iOS18_hpp */
