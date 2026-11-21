#pragma once

// Intentionally empty. SimCoreBridge uses PCHUsage = NoSharedPCHs so Unreal's shared PCH is not
// force-included into SimCore's translation units (keeping SimCore free of Unreal headers). UBT
// still requires an explicit private PCH for that mode; this empty one satisfies it with no effect.
