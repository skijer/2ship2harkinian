#include "TestSpeed.h"

#include <cstdlib>
#include <set>
#include <string>

namespace {

std::set<std::string> sUncappedOwners;

} // namespace

void TestSpeed_SetUncapped(const char* owner, bool isUncapped) {
    const std::string name = owner != nullptr ? owner : "";
    if (isUncapped) {
        sUncappedOwners.insert(name);
    } else {
        sUncappedOwners.erase(name);
    }
}

bool TestSpeed_IsUncapped(void) {
    // Local probe runs ask for it from the environment, before any mod or fleet-test is up.
    static const bool isProbeUncapped = std::getenv("S2H_TEST_TURBO") != nullptr;
    return isProbeUncapped || !sUncappedOwners.empty();
}
