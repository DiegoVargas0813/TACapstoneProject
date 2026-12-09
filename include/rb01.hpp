#pragma once

#include "iso8583_parser.hpp"
#include <string>

namespace payment_gateway {

// Returns "" for no decision, "30" for invalid dates,
// or "54" for an expired card.
std::string check_expiration(
    const ParsedMessage& request,
    int receipt_year
);

}