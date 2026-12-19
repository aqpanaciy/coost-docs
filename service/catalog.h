// SPDX-License-Identifier: MIT
#pragma once
#include "orders.h"

namespace catalog {
co::unique<co::rpc_service> service(int price);
json::any request(const shop::Item& item);
}
