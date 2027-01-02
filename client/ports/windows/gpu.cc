// On a laptop with two GPUs, the drivers of NVIDIA and AMD run a program on the
// faster one if the .exe exports these. A library's exports don't count.
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;         // NOLINT
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;  // NOLINT
}
