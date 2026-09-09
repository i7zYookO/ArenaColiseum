#pragma once

namespace ac::net::detail {

// ENet has process-wide initialization.  The game normally creates either a
// host or a client, while the loopback test creates both at the same time.
// These helpers keep those uses balanced and make cleanup deterministic.
bool AcquireENet();
void ReleaseENet();

}  // namespace ac::net::detail
