#ifndef VEINMINER_HPP
#define VEINMINER_HPP

#include "pumpkin_api.hpp"

namespace veinminer {
wit::Task<void> on_block_break(pumpkin::plugin::server::Server server,
                               const pumpkin::plugin::event::Event &event);
}

#endif
