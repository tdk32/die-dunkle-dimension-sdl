#include "game/innkeepers/innkeeper_quote.h"

namespace ddd {

static const ClassBinder<InnkeeperQuote> binder_InnkeeperQuote(
    "InnkeeperQuote", "res://scripts/innkeepers/innkeeper_quote.gd", [](ClassInfo& c) {
        c.field("applicable", &InnkeeperQuote::applicable);
        c.field("blocked_reason", &InnkeeperQuote::blocked_reason);
    });

}  // namespace ddd
