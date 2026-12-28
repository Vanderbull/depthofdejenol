#ifndef ENGINE_CORE_RNG_H
#define ENGINE_CORE_RNG_H

#include <cstdint>
#include <random>

// Deterministic engine RNG. std-only so the simulation core stays headless.
class Rng
{
public:
    explicit Rng(std::uint32_t seed);

    std::uint32_t next();
    int range(int n);       // 0 .. n-1; n <= 0 returns 0
    bool chance(int percent);

private:
    std::mt19937_64 engine_;
};

#endif // ENGINE_CORE_RNG_H