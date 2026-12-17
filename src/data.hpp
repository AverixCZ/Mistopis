#pragma once

#include "model.hpp"
#include <vector>

namespace mistopis {

const std::vector<GeoItem>& get_cr_items();
const std::vector<GeoItem>& get_evropa_items();
const std::vector<GeoItem>& get_svet_items();

inline const std::vector<GeoItem>& get_items(Region region) {
    switch (region) {
        case Region::CR:     return get_cr_items();
        case Region::Evropa: return get_evropa_items();
        case Region::Svet:   return get_svet_items();
    }
    return get_cr_items();
}

} // namespace mistopis
