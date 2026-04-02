//
//  kernelpatchfinder64_iOS18.hpp
//  libpatchfinder
//
//  Created by tihmstar on 08.06.22.
//

#ifndef kernelpatchfinder64_iOS18_hpp
#define kernelpatchfinder64_iOS18_hpp

#include "kernelpatchfinder64_iOS16.hpp"

namespace tihmstar {
namespace patchfinder {
    class kernelpatchfinder64_iOS18 : public kernelpatchfinder64_iOS16{
    public:
        using kernelpatchfinder64_iOS16::kernelpatchfinder64_iOS16;
        virtual loc_t find_vm_pages() override;
    };
}
}
#endif /* kernelpatchfinder64_iOS18_hpp */
